# MXCTL

Controls the Macronix MX83C305 chipset of a 386SX or 386DX board from DOS. It sets the cache, the
wait states, the bus clock, the refresh and the shadow RAM, and it can start a changed BIOS from
shadow RAM.

It needs DOS, a 386 in real mode and 64 KB of free memory. It stops if the chipset is another one,
or if a memory manager such as EMM386 is running. Settings last until the next reset. Put the
command in `AUTOEXEC.BAT` to keep them.

```
MXCTL                          Show all settings
MXCTL SPEED=2                  Slow the machine down for an old game
MXCTL SPEED=4                  Back to full speed
MXCTL CACHE=OFF READ=4 BENCH   Change two settings, then measure
MXCTL SAVE=FAST.CFG            Write the settings to a file
MXCTL @FAST.CFG                Use them
```

If one option is wrong, nothing is changed.

## Speed

| Option | Effect |
| --- | --- |
| `SPEED=1` to `4` | 1 is the slowest. Sets the cache, the cache hits and the refresh |
| `CACHE=ON`, `OFF` | The 8 KB cache in the chipset |
| `CACHE=2WAY`, `DIRECT` | How the cache is organized. Two way is better for most programs |
| `HITS=SLOW`, `NORMAL` | Extra delay for cache hits |
| `READ=2`, `3`, `4` | Wait states of a RAM read |
| `WRITE=1`, `2` | Wait states of a RAM write |
| `REFRESH=HIDDEN`, `NORMAL` | Hidden refresh is about 3 percent faster |
| `REFRESH=6` to `18` | Count of timer 1. 18 is normal, less is slower. It acts with hidden refresh off |
| `SLOWREF=ON`, `OFF` | 120 us refresh. Your DRAM has to be made for it |
| `BUS=1` to `5` | AT bus clock, the CPU clock divided by this number |
| `BUSWAIT=ON`, `OFF` | Extra wait state on the AT bus |
| `IODELAY=ON`, `OFF` | Pause after each port access |

My board has a 386SX at 40 MHz. Percent of its full speed:

| Level | Mixed code | RAM read | 8 KB read again | Divide |
| --- | --- | --- | --- | --- |
| `SPEED=4` | 100 | 100 | 100 | 100 |
| `SPEED=3` | 82 | 96 | 91 | 99 |
| `SPEED=2` | 39 | 78 | 63 | 95 |
| `SPEED=1` | 34 | 69 | 55 | 94 |

The CPU clock stays the same, so a program that only calculates hardly slows down. The board has no
turbo switch that software can reach.

`BUS=1` is for a CPU of about 16 MHz or less. At 40 MHz it runs the cards at 40 MHz and the serial
port stops working. MXCTL measures the CPU clock and asks for `FORCE` if the bus would go over
17 MHz. I have not tried it on a slow CPU.

## Memory

| Option | Effect |
| --- | --- |
| `SHADOW=RO` | Shadow RAM is read and protected |
| `SHADOW=RW` | Shadow RAM is read and can be written |
| `SHADOW=WO` | Reads come from the ROM, writes go to shadow RAM |
| `SHADOW=OFF` | Shadow RAM is not used |
| `SHADOW=D000,ON` | One 32 KB block, from C000 to E800. `OFF` turns it off |
| `NOCACHE=1,400000,1M` | RAM that is not cached: area 1 or 2, start address, size 64K to 4M |
| `RAMOFF=1,400000,64K` | The same, and the RAM is gone there, so a card can answer |
| `A20=KBC`, `ON` | The keyboard controller switches A20, or it is always on |
| `REG3D=40` | Writes a whole register. See the data sheet first |

`NOCACHE=1,OFF` and `RAMOFF=1,OFF` turn an area off.

`FORCE` allows settings that can crash the machine or lose data. The message says what the danger
is.

## Work on a BIOS without burning a chip

```
MXCTL BIOSSAVE=OLD.BIN         Save F0000 to FFFFF
MXCTL BIOSLOAD=NEW.BIN         Put a 64 KB BIOS in shadow RAM
MXCTL BIOSPOKE=E000,90,90      Or change single bytes, offset first
MXCTL BOOT=WARM                Start it
```

- `BOOT=WARM` resets the CPU. The BIOS in the chip must be the patched AMI BIOS `ami_mx_ext.bin`,
  or another one that keeps shadow RAM on such a reset. The stock AMI BIOS turns it off, and then
  the ROM starts.
- `BOOT=JUMP` jumps to FFFF:0000 in shadow RAM with no reset. Use it for a BIOS of another kind.
  After a real reset the chipset takes the first instruction from the ROM, and that leads to the
  wrong place in a foreign BIOS.
- The new BIOS must keep shadow RAM too, or it turns itself off. In `mx_example.asm` there is code
  that shows the steps.
- The reset button or a power off brings the BIOS in the chip back.

## Build

You need Open Watcom 2.0 and UASM 2.57. Put both on the path and run `wmake` in this folder.
`cache.inc` has the macros that turn the cache on and off. Use them in your own code, because the
simple way crashes the CPU or loses data.

The chipset routines have run on my board. The whole program under DOS has not run there yet.

