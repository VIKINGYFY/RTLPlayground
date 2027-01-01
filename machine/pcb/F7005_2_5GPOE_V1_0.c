#define MACHINE_CHIPSET RTL8372
#include "machine_defs.h"

/* NPA AP-7024-2.5G, PCB F7005-2.5GPOE-V1.0 */

__code const struct machine machine = {
	MACHINE_COMMON_SETTING,
	.log_to_phys_port = { NOP, NOP, NOP, 6, 1, 2, 3, 4, 5 },

	// Right SFP+ cage, port 6 on bus 0. Check bus order on other units.
	.sds_settings[0].usage = SDS_SFP,
	.sds_settings[0].sds_settings_t.sfp.pin_detect = GPIO37,
	.sds_settings[0].sds_settings_t.sfp.pin_los = GPIO_NA,
	.sds_settings[0].sds_settings_t.sfp.pin_tx_disable = GPIO_NA,
	.sds_settings[0].sds_settings_t.sfp.i2c = I2CBUS(GPIO47_I2C_SDA0, GPIO46_I2C_SCL0),

	// Left SFP+ cage, port 5 on bus 1
	.sds_settings[1].usage = SDS_SFP,
	.sds_settings[1].sds_settings_t.sfp.pin_detect = GPIO38,
	.sds_settings[1].sds_settings_t.sfp.pin_los = GPIO_NA,
	.sds_settings[1].sds_settings_t.sfp.pin_tx_disable = GPIO_NA,
	.sds_settings[1].sds_settings_t.sfp.i2c = I2CBUS(GPIO49_I2C_SDA1, GPIO48_I2C_SCL1),

	.reset_pin = GPIO_NA,		// no reset button fitted
	.flash_sio = 1,			// T25S40, not readable in DIO mode
	.high_leds = { .mux = LED_27 | LED_28_SYS | LED_29, .enable = LED_28_SYS | LED_29 },
	.port_led_set = { 0, 0, 0, 1, 0, 0, 0, 0, 1},
	.led_sets = {
		{ /* Copper: green at 2.5G, yellow below. */
			LEDS_2G5 | LEDS_LINK | LEDS_ACT,
			LEDS_1G | LEDS_100M | LEDS_10M | LEDS_LINK | LEDS_ACT,
			0,
			LEDS_2G5 | LEDS_LINK | LEDS_ACT,
		}, { /* One link/activity lamp per SFP+ cage. */
			LEDS_10G | LEDS_5G | LEDS_2G5 | LEDS_1G | LEDS_100M | LEDS_10M | LEDS_LINK | LEDS_ACT,
			LEDS_10G | LEDS_LINK,
			0,
			LEDS_COL | LEDS_DUPLEX,
		},
	},
	.led_mux_custom = 1,
	.led_mux = {
		0x0c, 0x0d, 0x0e, 0x10, 0x11, 0x12, 0x14, 0x3f, 0x15, 0x16,
		0x18, 0x0e, 0x19, 0x11, 0x12, 0x1a, 0x15, 0x16, 0x1c, 0x19,
		0x1a, 0x1d, 0x1d, 0x1e, 0x1e, 0x20, 0x21, 0x22
	},
};

MACHINE_CUSTOM_INIT(
	// Port LED pairs on pads 0/1, 3/4, 6/8, 10/12, 18/21 and 25/26.
	reg_read(RTL837X_REG_LED_GLB_IO_EN);
	REG_WRITE(RTL837X_REG_LED_GLB_IO_EN, (SFR_DATA_24 & 0xf8) | 0x06, 0x24, 0x15, 0x5b);
)
