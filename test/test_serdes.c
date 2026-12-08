#include "stdint.h"
#include "stdbool.h"
#include "stdio.h"
#include "string.h"

#include "rtl837x_common.h"
#include "rtl837x_sfr.h"
#include "rtl837x_regs.h"
#include "rtl837x_phy.h"
#include "rtl837x_serdes.h"
#include "rtl837x_pins.h"
#include "phy.h"
#include "sfp.h"
#include "timer.h"
#define FRIENDLY_NAME "HOSTTEST"
#include "machine/machine_defs.h"
#include "hw_mock.h"
#include "support.h"

extern unsigned int alarm(unsigned int);

#ifndef RTLP_TEST_PATCH_B
#define RTLP_TEST_PATCH_B 1
#endif

int tests_run, tests_failed;
volatile uint32_t ticks;
extern uint8_t sfp_buf[16];
const uint16_t bit_mask[16] = {
	1u<<0, 1u<<1, 1u<<2, 1u<<3, 1u<<4, 1u<<5, 1u<<6, 1u<<7,
	1u<<8, 1u<<9, 1u<<10, 1u<<11, 1u<<12, 1u<<13, 1u<<14, 1u<<15,
};
struct machine_runtime machine_detected;
struct timer rtl8224_release;

const struct machine machine = {
	.machine_name = FRIENDLY_NAME,
	.log_to_phys_port = {NOP, NOP, NOP, 5, 1, 2, 3, 4, 6},
	.sds_settings[0] = EPHY_RTL8221B(1, GPIO_NA),
	.sds_settings[1].usage = SDS_SFP,
	.sds_settings[1].sds_settings_t.sfp = {
		.pin_detect = GPIO_EXP(2), .pin_los = GPIO_NA,
		.pin_tx_disable = GPIO_EXP(1),
		.i2c = I2CBUS(GPIO47_I2C_SDA0, GPIO46_I2C_SCL0),
		.tx_disable_until_ready = true,
	},
	.sds_an_patch_b = RTLP_TEST_PATCH_B,
};

enum op_kind { OP_PHY_WR, OP_PHY_MOD, OP_SDS_WR, OP_SDS_MOD, OP_GPIO_OUT };
struct hw_op {
	enum op_kind kind;
	uint8_t a, b;
	uint16_t reg, mask, val;
};
#define MAX_OPS 256
static struct hw_op ops[MAX_OPS];
static int op_n;
static uint16_t sds_regs[2][64][32];
static bool pin_state[128];
static char log_buf[1024];
static size_t log_len;

static void record_op(enum op_kind k, uint8_t a, uint8_t b, uint16_t reg, uint16_t mask, uint16_t val)
{
	if (op_n < MAX_OPS)
		ops[op_n++] = (struct hw_op){ k, a, b, reg, mask, val };
}

static void reset_env(void)
{
	hw_reset();
	memset(ops, 0, sizeof(ops));
	memset(sds_regs, 0, sizeof(sds_regs));
	memset(pin_state, 0, sizeof(pin_state));
	memset(log_buf, 0, sizeof(log_buf));
	op_n = 0;
	log_len = 0;
	ticks = 0;
	machine_detected.isRTL8373 = 0;
	machine_detected.isN = 0;
	sfp_pins_last = 0x11;
	sfp_speed[0] = sfp_speed[1] = 0;
}

void delay(uint16_t t) { ticks += t; }
void write_char(char c) { if (log_len < sizeof(log_buf) - 1) log_buf[log_len++] = c; }
void print_string(const char *s) { while (*s) write_char(*s++); }
void print_string_no_syslog(const char *s) { print_string(s); }
void print_byte(uint8_t b) { (void)b; }
void print_short(uint16_t s) { (void)s; }
void print_phys_port(uint8_t p) { (void)p; }
void itoa(uint8_t v) { (void)v; }

void phy_read(uint8_t p, uint8_t d, uint16_t r) { (void)p; (void)d; (void)r; SFR_DATA_U16 = 0; }
void phy_write(uint8_t p, uint8_t d, uint16_t r, uint16_t v) { record_op(OP_PHY_WR, p, d, r, 0xffff, v); }
void phy_write_mask(uint16_t m, uint8_t d, uint16_t r, uint16_t v) { (void)m; (void)d; (void)r; (void)v; }
void phy_modify(uint8_t p, uint8_t d, uint16_t r, uint16_t m, uint16_t s) { record_op(OP_PHY_MOD, p, d, r, m, s); }
void sds_read(uint8_t s, uint8_t p, uint8_t r) { SFR_DATA_U16 = sds_regs[s & 1][p & 0x3f][r & 0x1f]; }
void sds_write_v(uint8_t s, uint8_t p, uint8_t r, uint16_t v) {
	sds_regs[s & 1][p & 0x3f][r & 0x1f] = v;
	record_op(OP_SDS_WR, s, p, r, 0xffff, v);
}
void sds_modify(uint8_t s, uint8_t p, uint8_t r, uint16_t m, uint16_t v) {
	uint16_t *slot = &sds_regs[s & 1][p & 0x3f][r & 0x1f];
	*slot = (*slot & ~m) | (v & m);
	record_op(OP_SDS_MOD, s, p, r, m, v);
}

void gpio_input_setup(uint8_t pin) { (void)pin; }
void gpio_output_setup(uint8_t pin, bool val) { pin_state[pin & 0x7f] = val; }
bool gpio_pin_test(uint8_t pin) { return pin_state[pin & 0x7f]; }
void gpio_output(uint8_t pin, bool val)
{
	pin_state[pin & 0x7f] = val;
	record_op(OP_GPIO_OUT, pin, 0, 0, 0, val ? 1 : 0);
}

bool sfp_read_block(uint8_t sfp, uint8_t reg, uint8_t len)
{
	(void)sfp;
	memset(sfp_buf, 0, sizeof(sfp_buf));
	if (reg == 11 && len == 2) {
		sfp_buf[0] = 0x06;
		sfp_buf[1] = 0x67;
	} else if (reg == 92 && len == 1) {
		sfp_buf[0] = 0x00;
	}
	return true;
}

static bool has_sds_write(uint8_t sds, uint8_t page, uint8_t reg, uint16_t val)
{
	for (int i = 0; i < op_n; i++)
		if (ops[i].kind == OP_SDS_WR && ops[i].a == sds && ops[i].b == page &&
		    ops[i].reg == reg && ops[i].val == val)
			return true;
	return false;
}

static void test_phy_config_se106(void)
{
	bool saw_758b_sds0 = false, saw_758b_sds1 = false;
	bool saw_d040_mmd31 = false, saw_d040_mmd30 = false;

	reset_env();
	phy_config(MAC_SDS0);
	for (int i = 0; i < op_n; i++) {
		if (ops[i].kind == OP_PHY_WR && ops[i].reg == 0x758b)
			saw_758b_sds0 = true;
		if (ops[i].kind == OP_PHY_MOD && ops[i].reg == 0xd040) {
			if (ops[i].b == PHY_MMD31 && ops[i].val == 0x0200)
				saw_d040_mmd31 = true;
			if (ops[i].b == PHY_MMD30)
				saw_d040_mmd30 = true;
		}
	}
	CHECK(!saw_758b_sds0, "MAC_SDS0 skips MMD30.0x758b reset");
	CHECK(saw_d040_mmd31 && !saw_d040_mmd30, "LCR6 0xd040 targets PHY_MMD31, not PHY_MMD30");

	reset_env();
	phy_config(MAC_SDS1);
	for (int i = 0; i < op_n; i++)
		if (ops[i].kind == OP_PHY_WR && ops[i].reg == 0x758b)
			saw_758b_sds1 = true;
	CHECK(saw_758b_sds1, "MAC_SDS1 still executes MMD30.0x758b reset");
}

static void test_sds_reg04_and_patch_table(void)
{
	bool saw_reg04_bit2 = false;

	reset_env();
	sds_pcs_config(0, SDS_SGMII, true);
	for (int i = 0; i < op_n; i++)
		if (ops[i].kind == OP_SDS_MOD && ops[i].a == 0 && ops[i].b == SDS_PAGE_CTRL00 &&
		    ops[i].reg == SDS_REG_CTRL00_REG04 && (ops[i].val & BITU16(2)))
			saw_reg04_bit2 = true;
#if RTLP_TEST_PATCH_B
	CHECK(saw_reg04_bit2, "SE106 keeps SDS0 0x00:0x04 bit 2 set for SGMII");
#else
	CHECK(!saw_reg04_bit2, "DX-1006N preserves legacy skip of SDS0 0x00:0x04 bit 2");
#endif

	reset_env();
	sds_pcs_config(1, SDS_10GBASER, true);
#if RTLP_TEST_PATCH_B
	CHECK(has_sds_write(1, 0x36, 0x14, 0x003F) && has_sds_write(1, 0x2E, 0x0C, 0xA217) &&
	      has_sds_write(1, 0x2E, 0x0D, 0xFE40) && has_sds_write(1, 0x2E, 0x15, 0xF5C1) &&
	      has_sds_write(1, 0x2E, 0x16, 0x0443),
	      "SE106 non-N loads 10G _b SerDes AN patch table");
#else
	CHECK(!has_sds_write(1, 0x36, 0x14, 0x003F) && has_sds_write(1, 0x2E, 0x0C, 0x9217),
	      "Default non-N board keeps 10G _a SerDes AN patch table");
#endif

	reset_env();
	sds_pcs_config(0, SDS_2G5_SGMII, true);
#if RTLP_TEST_PATCH_B
	CHECK(has_sds_write(0, 0x36, 0x14, 0x003F) && has_sds_write(0, 0x28, 0x07, 0x1201) &&
	      has_sds_write(0, 0x28, 0x15, 0xE7F1),
	      "SE106 non-N loads 2.5G _b SerDes AN patch table");
#else
	CHECK(!has_sds_write(0, 0x28, 0x07, 0x1201),
	      "Default non-N board keeps 2.5G _a SerDes AN patch table");
#endif

	reset_env();
	sds_pcs_config(0, SDS_1000BASEX, true);
	CHECK(has_sds_write(0, 0x24, 0x07, 0x1201) && has_sds_write(0, 0x24, 0x15, 0xE7C1),
	      "1G SerDes AN patch table applies its 1.25G entries");

	reset_env();
	sds_pcs_config(1, SDS_100FX, true);
#if RTLP_TEST_PATCH_B
	CHECK(has_sds_write(1, 0x26, 0x07, 0x1201) && has_sds_write(1, 0x26, 0x15, 0xE7C1),
	      "SE106 non-N loads 100FX _b SerDes AN patch table");
#else
	CHECK(!has_sds_write(1, 0x26, 0x07, 0x1201),
	      "Default non-N board keeps 100FX _a SerDes AN patch table");
#endif
}

static bool has_sds_mod(uint8_t sds, uint8_t page, uint8_t reg)
{
	for (int i = 0; i < op_n; i++)
		if (ops[i].kind == OP_SDS_MOD && ops[i].a == sds && ops[i].b == page && ops[i].reg == reg)
			return true;
	return false;
}

static void test_sds_poll_recovery(void)
{
	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, 0x000003e2);
	sds_poll_recovery(1);
	CHECK(op_n == 0, "SDS_OFF triggers no SerDes recovery");

	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, 0x000003e2);
	sds_regs[0][SDS_PAGE_CTRL01][SDS_REG_CTRL01_XSG_STS] = 0xc101;
	sds_poll_recovery(0);
	CHECK(op_n == 3 && has_sds_mod(0, 0, 0),
	      "SGMII with SIG_OK=1 & LINK_OK=0 triggers serdes_reset_x");

	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, 0x000003e2);
	sds_regs[0][SDS_PAGE_CTRL01][SDS_REG_CTRL01_XSG_STS] = 0xc111;
	sds_poll_recovery(0);
	CHECK(op_n == 0, "Healthy SGMII (0xc111) does not reset");

	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, 0x000003e2);
	sds_regs[0][SDS_PAGE_CTRL01][SDS_REG_CTRL01_XSG_STS] = 0x0000;
	sds_poll_recovery(0);
	CHECK(op_n == 0 && log_len == 0, "Inactive periodic poll stays silent");

	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, (0x1au << 5) | 0x02u);
	sds_regs[1][0x1f][0x15] = BITU16(6);
	sds_regs[1][SDS_PAGE_CTRL05][SDS_REG_CTRL05_10GR_STS] =
		SDS_CTRL05_10GR_STS_SYNC_OK | SDS_CTRL05_10GR_STS_LINK_OK | SDS_CTRL05_10GR_STS_HI_BER;
	sds_poll_recovery(1);
	CHECK(has_sds_mod(1, SDS_PAGE_FRC, SDS_REG_FRC),
	      "10GBASE-R with hi_ber triggers serdes_reset_r");

	reset_env();
	hw_reg_set(RTL837X_REG_SDS_MODES, (0x1au << 5) | 0x02u);
	sds_regs[1][0x1f][0x15] = BITU16(6);
	sds_regs[1][SDS_PAGE_CTRL05][SDS_REG_CTRL05_10GR_STS] =
		SDS_CTRL05_10GR_STS_SYNC_OK | SDS_CTRL05_10GR_STS_LINK_OK;
	sds_poll_recovery(1);
	CHECK(!has_sds_mod(1, SDS_PAGE_FRC, SDS_REG_FRC),
	      "Healthy 10GBASE-R triggers no FRC reset");
}

static void test_sfp_tx_disable_then_recovery(void)
{
	int tx_en_idx = -1, post_reset_idx = -1;

	reset_env();
	setup_sfp_gpio();
	CHECK(pin_state[GPIO_EXP(1)], "TX_DISABLE held high at boot");

	pin_state[GPIO_EXP(2)] = false;
	handle_sfp();
	ticks += SFP_WAKE_TICKS + 1;
	op_n = 0;
	sds_regs[1][0x1f][0x15] = BITU16(6);
	sds_regs[1][SDS_PAGE_CTRL05][SDS_REG_CTRL05_10GR_STS] = 0;
	handle_sfp();

	for (int i = 0; i < op_n; i++) {
		if (ops[i].kind == OP_GPIO_OUT && ops[i].a == GPIO_EXP(1) && ops[i].val == 0)
			tx_en_idx = i;
		if (tx_en_idx >= 0 && i > tx_en_idx &&
		    ops[i].kind == OP_SDS_MOD && ops[i].b == SDS_PAGE_FRC && ops[i].reg == SDS_REG_FRC) {
			post_reset_idx = i;
			break;
		}
	}
	CHECK(tx_en_idx >= 0, "sfp_module_read releases TX_DISABLE after sds_pcs_config");
	CHECK(post_reset_idx > tx_en_idx, "sds_poll_recovery executes after TX_DISABLE release");
}

int main(void)
{
	alarm(10);
	test_phy_config_se106();
	test_sds_reg04_and_patch_table();
	test_sds_poll_recovery();
	test_sfp_tx_disable_then_recovery();
	printf("test_serdes (patch_b=%d): %d checks, %d failed\n", RTLP_TEST_PATCH_B, tests_run, tests_failed);
	return tests_failed ? 1 : 0;
}
