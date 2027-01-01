#pragma codeseg BANK3
#pragma constseg BANK3

#include "8051.h"
#include "stdint.h"
#include "stdbool.h"

#include "rtl837x_sfr.h"
#include "rtl837x_regs.h"
#include "rtl837x_common.h"
#include "rtl837x_pins.h"
#include "rtl837x_phy.h"
#include "rtl837x_port.h"
#include "rtl837x_serdes.h"
#include "machine.h"
#include "phy.h"
#include "boot.h"
#include "sfp.h"
#include "timer.h"

extern __code const struct machine machine;

// SFP1 b0 = 1 => module missing, b1 = 1 => LOS;
// SFP2 b4 = 1 => module missing, b5 = 1 => LOS;

__xdata uint8_t sfp_pins_last;
__xdata uint8_t sfp_id[2][SFP_ID_SIZE];
__xdata bool sfp_ddm_inferred[2];
__xdata uint8_t sfp_buf[16];	/* scratch for one I2C transaction, the controller reads at most 16 bytes */
__xdata uint8_t sfp_speed[2];
static __xdata struct timer sfp_wake[2];
static __xdata uint8_t sfp_wake_state[2];

enum sfp_wake_state {
	SFP_WAKE_IDLE,
	SFP_WAKE_MODULE,
	SFP_WAKE_DDM,
	SFP_WAKE_RETRY,
};

static inline uint8_t sfp_rate_to_sds_config(uint8_t rate)
{
	if (rate == 0x1 || rate == 0x2)
		return SDS_100FX;
	if (rate == 0xc || rate == 0xd)
		return SDS_1000BASEX;
	if (rate >= 0x19 && rate <= 0x20)  // Ethernet 2.5 GBit
		return SDS_2500BASEX;
	if (rate >= 0x62) // Force higher rates to 10G (e.g., 25G, 50G)
		return SDS_10GBASER;

	return 0xff;
}

void sfp_print_info(uint8_t sfp) __banked
{
	for (uint8_t i = SFP_VENDOR; i < 60; i++) {
		if (i == 36)
			i = SFP_MODEL;
		uint8_t c = sfp_id[sfp][i];
		if (c)
			write_char(c);
	}
	write_char('\n');
}

/* A2h 96..110 holds the five live readings and Data_Not_Ready. */
bool sfp_read_ddm(uint8_t slot) __banked
{
	return !(sfp_id[slot][SFP_OPTIONS] & SFP_DDM_ADDRESS_CHANGE) &&
	       sfp_read_block(slot, SFP_A2(96), 15) && !(sfp_buf[14] & 1);
}

static bool sfp_probe_ddm(uint8_t sfp) __reentrant
{
	if (!sfp_read_ddm(sfp))
		return false;
	uint16_t voltage = ((uint16_t)sfp_buf[2] << 8) | sfp_buf[3];
	if (!voltage || voltage == 0xffff)
		return false;
	/* Without external calibration, Vcc is reported in units of 100 µV. */
	if (!(sfp_id[sfp][SFP_OPTIONS] & SFP_DDM_EXTERNAL_CAL) && (voltage < 25000 || voltage > 45000U))
		return false;

	/* Validate the A2h voltage alarm thresholds and the SFF-8472 CC_DMI sum. */
	uint8_t checksum = 0;
	for (uint8_t offset = 0; offset < 96; offset += 16) {
		if (!sfp_read_block(sfp, SFP_A2(offset), 16))
			return false;
		if (offset == 0) {
			uint16_t high = ((uint16_t)sfp_buf[8] << 8) | sfp_buf[9];
			uint16_t low = ((uint16_t)sfp_buf[10] << 8) | sfp_buf[11];
			if (high <= low)
				return false;
		}
		uint8_t length = offset == 80 ? 15 : 16;
		for (uint8_t i = 0; i < length; i++)
			checksum += sfp_buf[i];
	}
	return checksum == sfp_buf[15];
}

/* Initialize SFP GPIOs */
void setup_sfp_gpio(void) __banked
{
	for (uint8_t sfp = 0; sfp < 2; sfp++) {
		if (machine.sds_settings[sfp].usage != SDS_SFP)
			continue;
		__code const struct sfp_port *pins = &machine.sds_settings[sfp].sds_settings_t.sfp;
		gpio_input_setup(pins->pin_detect);
		gpio_input_setup(pins->pin_los);
		gpio_output_setup(pins->pin_tx_disable, pins->tx_disable_until_ready);
	}
}

static void sfp_disable_tx(uint8_t sfp)
{
	__code const struct sfp_port *pins = &machine.sds_settings[sfp].sds_settings_t.sfp;
	if (pins->tx_disable_until_ready)
		gpio_output(pins->pin_tx_disable, true);
}

static bool sfp_module_read(uint8_t sfp)
{
	/* Read the rate first. Publish the snapshot only after all six blocks. */
	if (!sfp_read_block(sfp, 0, 16) || !sfp_buf[0] || sfp_buf[0] == 0xff)
		return false;
	uint8_t rate = sfp_buf[SFP_RATE];
	if (sfp_speed[sfp] == SFP_SPEED_100M)
		rate = 0x1;
	else if (sfp_speed[sfp] == SFP_SPEED_1G)
		rate = 0xc;
	else if (sfp_speed[sfp] == SFP_SPEED_2G5)
		rate = 0x19;
	else if (sfp_speed[sfp] == SFP_SPEED_10G)
		rate = 0x69;
	uint8_t mode = sfp_rate_to_sds_config(rate);
	if (mode == 0xff)
		return false;
	for (uint8_t offset = 0; offset < SFP_ID_SIZE; offset += 16) {
		if (offset && !sfp_read_block(sfp, offset, 16))
			return false;
		memcpy(sfp_id[sfp] + offset, sfp_buf, 16);
	}
	/* FFh uses the extended rate in A0h byte 66. */
	if (rate == 0xff && !sfp_id[sfp][66])
		return false;
	print_string("  Rate: "); print_byte(rate);
	print_string("  Encoding: "); print_byte(sfp_id[sfp][SFP_ENCODING]);
	print_string("  Module: ");
	sfp_print_info(sfp);

	sds_pcs_config(sfp, mode, true);
	__code const struct sfp_port *pins = &machine.sds_settings[sfp].sds_settings_t.sfp;
	if (gpio_pin_test(pins->pin_detect)) {
		sds_pcs_config(sfp, SDS_OFF, false);
		return false;
	}
	if (pins->tx_disable_until_ready)
		gpio_output(pins->pin_tx_disable, false);

	/* Probe unadvertised diagnostics only on a directly addressable SFP. */
	if (sfp_id[sfp][0] == 3 &&
	    !(sfp_id[sfp][SFP_OPTIONS] & (SFP_DDM_SUPPORTED | SFP_DDM_ADDRESS_CHANGE))) {
		timer_set(&sfp_wake[sfp], CLOCK_SECOND);
		sfp_wake_state[sfp] = SFP_WAKE_DDM;
	}
	return true;
}

bool sfp_ready(uint8_t sfp) __banked
{
	return !(sfp_pins_last & (1 << (sfp << 2))) && sfp_wake_state[sfp] != SFP_WAKE_MODULE;
}

static void sfp_schedule_setup(uint8_t slot)
{
	sfp_ddm_inferred[slot] = false;
	sfp_wake_state[slot] = SFP_WAKE_MODULE;
	timer_set(&sfp_wake[slot], SFP_WAKE_TICKS);
}

static void sfp_poll_module(uint8_t slot)
{
	if (!timer_expired(&sfp_wake[slot]))
		return;

	uint8_t state = sfp_wake_state[slot];
	sfp_wake_state[slot] = SFP_WAKE_IDLE;
	timer_set(&sfp_wake[slot], 5 * CLOCK_SECOND);
	if (state == SFP_WAKE_MODULE) {
		if (!sfp_module_read(slot))
			sfp_schedule_setup(slot);
	} else if (state == SFP_WAKE_DDM || state == SFP_WAKE_RETRY) {
		sfp_ddm_inferred[slot] = sfp_probe_ddm(slot);
		if (!sfp_ddm_inferred[slot] && state == SFP_WAKE_DDM)
			sfp_wake_state[slot] = SFP_WAKE_RETRY;
	} else if (sfp_speed[slot] == SFP_SPEED_AUTO && sfp_read_block(slot, SFP_RATE, 1)) {
		/* A copper module may change its host rate without a presence edge. */
		uint8_t rate = sfp_buf[0];
		if (rate != sfp_id[slot][SFP_RATE] && rate != 0xff && sfp_rate_to_sds_config(rate) != 0xff) {
			sfp_disable_tx(slot);
			sfp_schedule_setup(slot);
		}
	}
}

void handle_sfp(void) __banked
{
	for (__xdata uint8_t sds = 0; sds < 2; sds++) {
		if (machine.sds_settings[sds].usage != SDS_SFP)
			continue;

		__xdata uint8_t port = sds == 1 ? MAC_SDS1 : MAC_SDS0;

		if (!gpio_pin_test(machine.sds_settings[sds].sds_settings_t.sfp.pin_detect)) {
			if (sfp_pins_last & (0x1 << (sds << 2))) {
				sfp_pins_last &= ~(0x01 << (sds << 2));
				sfp_disable_tx(sds);
				print_string("\n<MODULE INSERTED>  port: "); print_phys_port(port); write_char('\n');
				sfp_schedule_setup(sds);
			} else {
				sfp_poll_module(sds);
			}
		} else {
			if (!(sfp_pins_last & (0x1 << (sds << 2)))) {
				sfp_pins_last |= 0x01 << (sds << 2);
				sfp_wake_state[sds] = SFP_WAKE_IDLE;
				sfp_ddm_inferred[sds] = false;
				sfp_disable_tx(sds);
				print_string("\n<MODULE REMOVED>  port: "); print_phys_port(port); write_char('\n');
				sds_pcs_config(sds, SDS_OFF, false);
			}
		}

		if (machine.sds_settings[sds].sds_settings_t.sfp.pin_los == GPIO_NA)
			continue;
		if (!gpio_pin_test(machine.sds_settings[sds].sds_settings_t.sfp.pin_los)) {
			if (sfp_pins_last & (0x2 << (sds << 2))) { // 0x2 0x08
				sfp_pins_last &= ~(0x02 << (sds << 2));
				print_string("\n<SFP-RX OK>  port: "); print_phys_port(port); write_char('\n');
			}
		} else {
			if (!(sfp_pins_last & 0x2 << (sds << 2))) {
				sfp_pins_last |= 0x02 << (sds << 2);
				print_string("\n<SFP-RX LOS>  port: "); print_phys_port(port); write_char('\n');
			}
		}
	}
}
