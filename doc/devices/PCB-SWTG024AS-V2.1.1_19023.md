# PCB-SWTG024AS-V2.1.1_19023

## SODOLA SL902-SWTGW124AS (managed, 2 MiB)

PCB silkscreen: `PCB-SWTG024AS-V2.1.1_19023`

The build selects the RTL8372 family. Build with `make MACHINE=SODOLA_SL902_SWTGW124AS`. This target reuses the
[V2.1.0 profile](PCB-SWTG024AS-V2.1.0_19023.md).
The V2.1.0 build at `1a97904` worked on this board.

<img src="photos/PCB-SWTG024AS-V2.1.1_19023/pcb_top.jpg" alt="Top of the V2.1.1 PCB" width="600" />

## SODOLA SL902-SWTG024AS (unmanaged, 512 KiB)

Build with `make MACHINE=SODOLA_SL902_SWTG024AS`. The RTL8372N board
has four 2.5G ports, two SFP+ cages and a PUYA P25D40SH Flash.
Use a [programmer](../flashing.md#programmer) for installation and updates.
Check the revision carefully. A managed unit with the same model number
uses [V2.1.0](PCB-SWTG024AS-V2.1.0_19023.md).

<img src="photos/PCB-SWTG024AS-V2.1.1_19023/sl902-swtg024as-v2.1.1_top.jpg" alt="Unmanaged SODOLA board" width="600" />
