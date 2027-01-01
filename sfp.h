#ifndef SFP_H
#define SFP_H

#define SFP_WAKE_TICKS	100

/* A0h identification, with the original padding and checksums. */
#define SFP_ID_SIZE	96
#define SFP_ENCODING	11
#define SFP_RATE	12
#define SFP_VENDOR	20
#define SFP_MODEL	40
#define SFP_SERIAL	68
#define SFP_OPTIONS	92

#define SFP_DDM_SUPPORTED	0x40
#define SFP_DDM_EXTERNAL_CAL	0x10
#define SFP_DDM_ADDRESS_CHANGE	0x04
#define SFP_A2(offset)		(0x80 | (offset))

extern __xdata uint8_t sfp_pins_last;
extern __xdata uint8_t sfp_id[2][SFP_ID_SIZE];
extern __xdata bool sfp_ddm_inferred[2];
extern __xdata uint8_t sfp_speed[2];

void sfp_print_info(uint8_t sfp) __banked;
bool sfp_read_ddm(uint8_t slot) __banked;
void setup_sfp_gpio(void) __banked;
bool sfp_ready(uint8_t sfp) __banked;
void handle_sfp(void) __banked;

#endif
