# Patched AMI BIOS

`ami_mx_ext.bin` is a patched AMI BIOS for a 386SX board with the MX83C305. It adds chipset options
to ADVANCED CMOS SETUP. It is made from the BIOS of my board, a TK83305P9-4N-D-02, with this ID on
the start screen:

```
30-0000-001277-00101111-060692-MXIC
```

Burn it to a 27C512 or another 64 KB EPROM. Keep the original chip. I have used an earlier version
of this patch on my board with a video card, but not this one yet.

| File | Content |
| --- | --- |
| `ami_mx_ext.bin` | The patched BIOS, 64 KB |
| `build_ami386.py` | Makes the patched BIOS from the stock BIOS |
| `ami_mx.asm` | The new code |

## Build

You only need this to change the patch. It takes Python 3, NASM on the path and a dump of the stock
BIOS with this SHA1:

```
e76db9679bb1505281a5937e8ea0cd19e760327f
```

The script refuses other versions, such as the one with an ID that ends in `MXP9`.

```
python build_ami386.py stock.bin
```

`stock.bin` is your dump. The script writes `ami_mx_ext.bin` and prints its SHA1, which must be:

```
f4e662ef2d595cfff8a4b22397d4925a7abbdb23
```

## New options

| Option | Default | Effect |
| --- | --- | --- |
| Shadow RAM Write Protect | Enabled | Disabled leaves shadow RAM open for writes |
| AT Bus Clock SCLK/1 | Disabled | The AT bus at about the full CPU clock, for a CPU of about 16 MHz or less. At 40 MHz the serial port stops working |
| Slow Refresh (120 us) | Disabled | Needs DRAM made for slow refresh |
| DRAM Extra Wait State | Enabled | Disabled is the faster DRAM timing of the chipset. It made no difference in speed on my board |
| AT Bus Extra Wait States | Disabled | For slow cards |
| Manual Bus Clock With AUTO | Disabled | AT Bus Clock also works with AUTO Config on. The stock BIOS hides this option |

## Other changes

- A reset of the CPU alone keeps shadow RAM. So you can change the BIOS in shadow RAM and start it
  with MXCTL. The reset button and a power off bring back the BIOS in the chip.
- The BIOS flushes the cache before it turns it off. The stock BIOS loses changed data there.
- Hidden Refresh is Disabled in both sets of defaults.
- The system and video BIOS in shadow RAM are write protected by default.
- Internal Cache Memory, BootSector Virus Protection and Weitek Processor are gone from the setup
  and always off.
- Color set 3 is gray text on blue with a white selection bar. F2 and F3 step through the sets.

## Notes

- If a setting stops the board, put the original chip back and load the BIOS defaults. That resets
  the new options too.
- `ami_mx.asm` is the code that goes into an unused part of the BIOS. `build_ami386.py` has the list
  of all other changes.
