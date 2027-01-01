# Macronix MX83C305 386 chipset

Reverse engineered registers of the Macronix MX83C305, a 386SX and 386DX chipset with an 8 KB
write-back cache. There is no public data sheet that I could find. The register facts come from
disassembled AMI and MR BIOS images and from measurements on a 40 MHz 386SX board with 8 MB.

| Folder | Content |
| --- | --- |
| `docs/` | Register reference and example code: DRAM sizing, shadow RAM, cache, warm start |
| `mxctl/` | MXCTL, a DOS program that sets the registers |
| `bios/` | Patched AMI BIOS `30-0000-001277-00101111-060692-MXIC`, ready to burn, and the source of the patch |

The chipset is at index port `22h` and data port `23h`, registers `30h` to `3Fh`.

## Features

Changes of the patched BIOS from the stock AMI BIOS.

New options in ADVANCED CMOS SETUP:

| Option | Register | Default |
| --- | --- | --- |
| Shadow RAM Write Protect | `3Ah` bit 6, 0 = protected | Enabled |
| AT Bus Clock SCLK/1 | `3Bh` bit 5 | Disabled |
| Slow Refresh (120 us) | `3Dh` bit 7 | Disabled |
| DRAM Extra Wait State | `3Dh` bit 6 | Enabled |
| AT Bus Extra Wait States | `3Dh` bits 3:2 | Disabled |
| Manual Bus Clock With AUTO | `3Dh` bits 1:0 can be set with AUTO Config on. Hidden in the stock BIOS | Disabled |

Cache:

- Cache off reads 32 KB before it clears `3Eh` bit 4, so changed lines reach RAM. The stock BIOS
  only clears the bit and loses them.
- Cache on keeps `F0000h` to `FFFFFh` uncached through `35h` and `36h` during the switch. Without
  that the CPU can crash when it runs from shadow RAM.
- The late POST changes to `3Ah` and `3Eh` are made with the cache off.

Warm start:

- After a reset of the CPU alone, POST keeps `3Ah` bit 7 and the bank types in `3Ch`, and runs on
  from shadow RAM. A BIOS changed in shadow RAM starts without an EPROM.
- The ROM checksum and DRAM bank sizing are skipped in that case.
- The reset line and power on clear `3Ah` bit 7, and POST starts from the ROM.

Defaults and setup:

- Hidden refresh is off in both sets of defaults, `3Eh` bit 1 = 1.
- The system and video BIOS in shadow RAM are write protected. The stock BIOS leaves `3Ah` bit 6 set
  when no other block is shadowed.
- Internal Cache Memory, BootSector Virus Protection and Weitek Processor are removed and always
  off.
- Color set 3 is gray on blue with a white selection bar. Blinking is off in setup.

The new code is 670 bytes at `F000:CF40`, in unused space. `bios/README.md` has the build steps.

## Links

- [Chipset information on The Retro Web](https://theretroweb.com/chipsets/645)
- [My motherboard and BIOS images](https://theretroweb.com/motherboards/s/tk-tk83305p9-4n-d-02)

## License

MIT, see `LICENSE`. It does not cover `bios/ami_mx_ext.bin`. The AMI BIOS in it is copyright American
Megatrends.
