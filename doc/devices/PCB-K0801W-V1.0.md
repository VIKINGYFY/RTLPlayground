# PCB-K0801W-V1.0

First revision of the board used in the unmanaged Hisource `Hi-K0801WS` switch. Layout and part placement are nearly identical to
[PCB-K0801W-V2.0](PCB-K0801W-V2.0.md), and it uses the same board definition.

### Brands

* Hisource Hi-K0801WS V1.0 (RTL8373, 2 MiB Flash)

The [board report](https://github.com/RTLPlayground/firmware/pull/1166)
covers 1G on all eight RJ45 ports, 2.5G on ports 1, 3 and 8 and the copper
LEDs. SFP+ operation on this revision still needs confirmation.

### Programming

Build with `make MACHINE=HISOURCE_HI_K0801WS_V1_0`.

Installation requires the SPI clamp, see
[flashing the ROM directly](../flashing.md#programmer).

### PCB overview

**Board markings**
- Top silkscreen: PCB-K0801W-V1.0 / DIP-K0801WS-V1.0

Top side

<img src="photos/PCB-K0801W-V1.0/PCB-top.jpg" width="600" />

Bottom

<img src="photos/PCB-K0801W-V1.0/PCB-bottom.jpg" width="600" />
