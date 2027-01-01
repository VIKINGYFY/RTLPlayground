/*
 * Hasivo HS104PTI, adapted from Jukka Pirinen's standalone driver and
 * nagug's port in coolsnowwolf/RTLPlayground #46. Public domain.
 */
#include "rtl837x_common.h"
#include "rtl837x_regs.h"
#include "rtl837x_sfr.h"
#include "rtl837x_pins.h"
#include "poe.h"

#pragma codeseg BANK1
#pragma constseg BANK1

#define POWERED    0x01
#define VOLTAGE    0x02
#define CURRENT    0x04
#define DEVICE_ID  0x0c
#define PD_CLASS   0x0d
#define ENABLE     0x14
#define EXECUTE    0x40
#define POWER      0x21

__xdata struct poe_port_status poe_status;
__xdata uint8_t poe_enabled_ports;

static __xdata uint8_t valid, powered;
static __xdata uint8_t volts[2], classes[POE_PORT_COUNT];
static __xdata uint16_t current[POE_PORT_COUNT];

static bool read_reg(uint8_t addr, __xdata uint8_t reg)
{
	if (!i2c_transfer(hs104.i2c, addr, reg, 1))
		return false;
	reg_read(RTL837X_REG_I2C_OUT);
	return true;
}

// The controller exposes the high six bits first, one register at a time.
static uint16_t sample(uint8_t addr, __xdata uint8_t reg)
{
	if (!read_reg(addr, reg))
		return UINT16_MAX;
	uint8_t hi = SFR_DATA_0 & 0x3f;
	if (!read_reg(addr, reg + 1))
		return UINT16_MAX;
	return ((uint16_t)hi << 8) | SFR_DATA_0;
}

// Channels 0..3 occupy bits 3..0. Verify all four before accepting a write.
static bool apply_ports(uint8_t chip, __xdata uint8_t ports)
{
	uint8_t addr = hs104.addr[chip];
	if (!read_reg(addr, DEVICE_ID) || SFR_DATA_0 != 0x91 || !read_reg(addr, ENABLE))
		return false;
	uint8_t value = SFR_DATA_0 & 0xf0;
	if (chip)
		ports >>= 4;
	for (uint8_t bit = 8; bit; bit >>= 1) {
		if (ports & 1)
			value |= bit;
		ports >>= 1;
	}
	if (value == SFR_DATA_0)
		return true;
	REG_WRITE(RTL837X_REG_I2C_OUT, 0, 0, 0, value | EXECUTE);
	return i2c_transfer(hs104.i2c, addr, ENABLE, 0) && read_reg(addr, ENABLE) &&
	       !((SFR_DATA_0 ^ value) & 0x0f);
}

bool poe_set_port(uint8_t port, __xdata bool enabled) __banked
{
	if (port >= POE_PORT_COUNT)
		return false;
	uint8_t mask = 1u << port;
	uint8_t ports = enabled ? poe_enabled_ports | mask : poe_enabled_ports & ~mask;
	if (!apply_ports(port >> 2, ports)) {
		valid &= port < 4 ? 0xf0 : 0x0f;
		return false;
	}
	poe_enabled_ports = ports;
	if (!enabled)
		powered &= ~mask;
	return true;
}

static bool poll_chip(uint8_t chip)
{
	uint8_t addr = hs104.addr[chip];
	if (!apply_ports(chip, poe_enabled_ports) || !read_reg(addr, POWERED))
		return false;
	uint8_t status = SFR_DATA_0 & 0x0f;
	uint16_t voltage = 0;
	if (status) {
		voltage = sample(addr, VOLTAGE);
		if (!voltage || voltage == UINT16_MAX)
			return false;
		volts[chip] = (voltage + 50) / 100;
	}
	for (uint8_t ch = 0; ch < 4; ch++) {
		if (!(status & (8 >> ch)))
			continue;
		uint8_t port = chip * 4 + ch;
		uint16_t ma = sample(addr, CURRENT + 2 * ch);
		if (ma == UINT16_MAX)
			return false;
		if (!ma) {
			// Power and voltage are in 10 mW and 10 mV units.
			uint16_t power = sample(addr, POWER + 2 * ch);
			if (power == UINT16_MAX)
				return false;
			uint32_t derived = (uint32_t)power * 1000 / voltage;
			if (derived > 0x3fff)
				return false;
			ma = derived;
		}
		if (!read_reg(addr, PD_CLASS + ch))
			return false;
		current[port] = ma;
		classes[port] = SFR_DATA_0 <= 8 ? SFR_DATA_0 : 0xff;
		powered |= 1u << port;
	}
	return true;
}

void poe_poll(void) __banked
{
	// Publish each controller independently. A failed sample hides stale data.
	powered = 0;
	valid = poll_chip(0) ? 0x0f : 0;
	if (poll_chip(1))
		valid |= 0xf0;
}

void poe_bringup(void) __banked
{
	poe_poll();
}

bool poe_get_port(uint8_t port) __banked
{
	if (port >= POE_PORT_COUNT || !(valid & (1u << port)))
		return false;
	uint8_t mask = 1u << port;
	poe_status.admin = (poe_enabled_ports & mask) != 0;
	poe_status.on = (powered & mask) != 0;
	poe_status.volts = poe_status.on ? volts[port >> 2] : 0;
	poe_status.milliamps = poe_status.on ? current[port] : 0;
	poe_status.class_id = poe_status.on ? classes[port] : 0xff;
	return true;
}
