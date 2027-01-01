# Hasivo S1100WP-8GT-1SX-SE

RTL8373-based 8×2.5G PoE + 1×SFP+ switch. Check the main board marking
`S1100W-8GT-1SX_SE V1.05` and the dual HS104PTI daughterboard.

| Product | Build command |
| --- | --- |
| Hasivo S1100WP-8GT-1SX-SE | `make MACHINE=HASIVO_S1100WP_8GT_1SX_SE` |
| keepLINK KP-9000-9XHPML-X V1.05 | `make MACHINE=KEEPLINK_KP_9000_9XHPML_X_V1_05` |

The keepLINK V1.05 report identifies a 52 V, 2.3 A supply and an
`HS-8port-PSE-MG-NEW V1.05` daughterboard. V1.1, V1.2 and V3.1 use
[different boards](../supported_devices.md). Photos and label below
describe the Hasivo unit.

### Label specifications

- **Manufacturer**: Hasivo
- **Model**: S1100WP-8GT-1SX-SE
- **Ports**:
  - 8 × RJ45: 10/100/1000/2500 Mbps with PoE
  - 1 × SFP: 1G / 2.5G / 10G
- **Power input**: DC 52V 2.5A
- **Stock firmware defaults**: IP 192.168.0.1, user/password `admin`/`admin`

### What works

- All eight 2.5GBASE-T RJ45 ports at 10/100/1000/2500 Mbps
- SFP port supporting 1G, 2.5G and 10G modules
- LEDs: green (2.5G) and amber (1G/100M/10M) per copper port; combined link/act on the SFP port

### Photos

Front panel:

<img src="photos/S1100W-8GT-1SX_SE_V1.05/front.jpg" width="600" />

Label:

<img src="photos/S1100W-8GT-1SX_SE_V1.05/label.jpg" width="600" />

### PCB overview

Top side:

<img src="photos/S1100W-8GT-1SX_SE_V1.05/pcb_top.jpg" width="600" />

Bottom side:

<img src="photos/S1100W-8GT-1SX_SE_V1.05/pcb_bottom.jpg" width="600" />

### Port layout

| Logical port | Physical port | Type   |
|--------------|---------------|--------|
| 0-7          | 1-8           | Copper |
| 8            | 9             | SFP    |

### LED configuration

Copper ports use LED SET0, the SFP port uses LED SET1.

| SET  | LED0                                          | LED2                                                 |
|------|-----------------------------------------------|------------------------------------------------------|
| SET0 | Green — lights on 2.5G link with activity     | Amber — lights on 1G / 100M / 10M link with activity |
| SET1 | All speeds — lights on any link with activity | —                                                    |

### SFP GPIO assignments

| SFP (logical 8) | pin_detect (ModAbs) | pin_los | pin_tx_disable | SerDes | I2C SDA         | I2C SCL             |
|-----------------|---------------------|---------|----------------|--------|-----------------|---------------------|
| SFP             | GPIO30_ACL_BIT3_EN  | GPIO37  | GPIO_NA        | SDS1   | GPIO39_I2C_SDA4 | GPIO40_I2C_SCL3_MDC1 |

### Machine configuration

- `reset_pin`: GPIO54_ACL_BIT2_EN
- High LEDs (pads 27-29): mux = `LED_27 | LED_28_SYS | LED_29`, enable = `LED_28_SYS | LED_29`

### PoE

Both targets use hardware I²C bus 0 (SCL GPIO46, SDA GPIO47). Each
HS104PTI controls four copper ports. The 7-bit addresses are `0x0d`
for ports 1–4 and `0x15` for ports 5–8. No controller image is needed.

Use **Ports** or `poe port <1-8> <on|off>` and **Save to flash**. Ports
default to enabled. The switch verifies each enable mask by readback
and reapplies saved settings after boot. It polls power, voltage, current
and class once per second. An unavailable controller affects only its
four readings. The SFP+ cage is outside the PoE port range.

The [LEDE report](https://github.com/coolsnowwolf/RTLPlayground/pull/46)
covers port switching and loads on both controllers of the keepLINK
V1.05. Verify the local driver on each board before relying on it.
