# MX83C305 and MX83C306

*Register reference for BIOS writers*

Macronix 386 chipset with a built-in 8 KB cache. No data sheet is available.
Everything here comes from disassembled BIOSes and from one 40 MHz board.

| Mark | Source |
| --- | --- |
| B | Seen working on the board |
| S | Named by the setup texts of the AMI BIOS |
| C | Read from BIOS code, not confirmed on hardware |

The BIOSes are AMI 06/06/92 (`30-0000-001277-00101111-060692-MXIC`), the BIOS for
the board, and MR BIOS 1.40 and 1.51 for this chipset.

## Register access

| Port | Use |
| --- | --- |
| `22h` | Index, write |
| `23h` | Data, read and write |

- Write the index before every data access, with interrupts off.
- Put a short I/O delay (two `jmp $+2`) after each access.
- `30h` to `32h`, `34h` to `36h`, `3Ah` and `3Ch` to `3Eh` read back all 8 bits (B). So does
  `3Bh`, except that bit 4 hangs the board when it is set.
- `37h` reads back bits 4:0. Bits 6:5 always read 1 and bit 7 reads 0 (B).
- `33h`, `38h`, `39h` and `3Fh` do not read back (B). They show the value of the register
  that was read before them.
- Every index outside `30h` to `3Fh` reads FF (B).
- Cyrix and TI 486 CPUs use the same ports for their own registers, `C0h` to
  `CFh` and `FEh`. Stay inside `30h` to `3Fh`.
- No ID register is known. The BIOSes seen assume the chipset is there.

<!-- same page -->

## Register values

All values are hex. "Reset" is what the chip holds after a pulse on the reset line of the
board (B).

| Reg | Reset | AMI init | AMI BIOS defaults | AMI Power-On defaults | MR 1.51 init | Board |
| --- | --- | --- | --- | --- | --- | --- |
| `30h` | 00 | 00 | 00 | 00 | Bits 5:0 = 0 | Not read |
| `34h` | 00 | 00 | 00 or FF | 00 or FF | 00 | 00 |
| `35h` | 00 | 00 | 00 | 00 | 00 | 00 |
| `36h` | 00 | 00 | 00 or 09 | 00 or 09 | 00 | 00 |
| `3Ah` | 00 | 00 | C1 | C0 | 00 | 80 |
| `3Bh` | 00 | 01 | 01 | 01 | Bits 3:0 = 3 | 01 |
| `3Ch` | 01 | 03 | Sized | Sized | 0F | 0C |
| `3Dh` | 00 | 43 | 40 | 40 | 4C | 40 |
| `3Eh` | 00 | 06 | 94 | 04 | 0E | 56 |

- **Reset** also gives `31h` and `32h` = 00 and `37h` = 60. Two power-ons gave the same values
  as a reset.
- **AMI init** is the table written early in POST.
- **AMI BIOS defaults** and **AMI Power-On defaults** are the two choices in the
  setup menu, taken as the registers stand at boot. The second is the fail-safe set.
  It is not the reset state of the chip. Both have AUTO Config off, so the wait states
  differ from the AUTO values in "Timing by CPU speed". Both have hidden refresh on.
- **Board** is a set that ran on the 40 MHz board, read back from the chip. Hidden
  refresh is off in it.
- MR BIOS keeps `30h` bits 7:6 and `3Bh` bits 7:4. 1.40 differs only in `3Eh` = 8E.
- `31h` to `33h`, `38h`, `39h` and `3Fh` are not used by any BIOS seen.

## Register bits

### 3Ah Shadow RAM

| Bit | Meaning | Source |
| --- | --- | --- |
| 7 | 1 = reads come from shadow RAM. `F0000h` to `FFFFFh` needs no other bit | B |
| 6 | 1 = shadow RAM takes writes. 0 = write protected | B |
| 5 | Block `E8000h`, 32 KB | S, B |
| 4 | Block `E0000h`, 32 KB | S, B |
| 3 | Block `D8000h`, 32 KB | S, B |
| 2 | Block `D0000h`, 32 KB | S, B |
| 1 | Block `C8000h`, 32 KB | S, B |
| 0 | Block `C0000h`, 32 KB | S, B |

All 256 values were tried on the board. Bits 7 and 6 work on every block that is on:

| Bits 7:6 | Reads | Writes |
| --- | --- | --- |
| 00 | ROM or AT bus | AT bus |
| 01 | ROM or AT bus | Shadow RAM |
| 10 | Shadow RAM | Nothing changes |
| 11 | Shadow RAM | Shadow RAM |

With 01 a block can be copied onto itself: read from ROM, write to RAM. MR BIOS does that.

### 3Bh Keyboard controller

| Bit | Meaning | Source |
| --- | --- | --- |
| 7:6, 3:2 | Unknown, AMI writes 0. They read back, with no effect seen | B |
| 5 | 1 = AT bus about 3.7 times as fast as at SCLK/5. That is close to SCLK/1, 40 MHz there, and the serial port stops working. Meant for a CPU of about 16 MHz or less. The board has only run it at 40 MHz | B |
| 4 | Unknown. The board hangs when it is set | B |
| 1 | 1 = the keyboard controller commands switch A20. 0 = A20 is always on | S, B |
| 0 | Unknown, always 1 in the BIOSes. No effect seen | C, B |

### 3Ch DRAM bank types

| Bits | Bank |
| --- | --- |
| 1:0 | 0 |
| 3:2 | 1 |
| 5:4 | 2 |
| 7:6 | 3 |

The types are in "Finding the RAM".

### 3Dh Bus clock and DRAM timing

| Bit | Meaning | Source |
| --- | --- | --- |
| 7 | Refresh period: 0 = 15 us, 1 = 120 us (slow refresh DRAM only). 4 percent faster | C, B |
| 6 | DRAM timing: 1 = slower, 0 = faster. No change in speed on the board | C |
| 5 | 1 = I/O recovery time on. Adds 0.8 us to a port write at SCLK/5 | S, B |
| 4 | Always 0 in the BIOSes. 1 = a small extra delay, ROM reads 1 percent slower and port reads up to 9 | C, B |
| 3 | 1 = extra AT bus wait state, ROM reads 13 percent slower. MR BIOS sets bits 2 and 5 too | C, B |
| 2 | Set with bit 3 by MR BIOS. No change in ROM or port speed on the board | C, B |
| 1:0 | AT bus clock: 00 = SCLK/5, 01 = SCLK/2, 10 = SCLK/3, 11 = SCLK/4 | S, B |

### 3Eh CPU speed, cache and wait states

| Bit | Meaning | Source |
| --- | --- | --- |
| 7 | Cache: 0 = direct mapped, 1 = two way | S, B |
| 6:5 | CAS read: 00 = 3 W/S, 01 = 2 W/S, 10 = 4 W/S, 11 = not used, hangs the board | S, B |
| 4 | 1 = cache on | B |
| 3 | Unknown. MR BIOS sets it, AMI does not. No effect seen on the board | |
| 2 | CAS write: 0 = 1 W/S, 1 = 2 W/S | S, B |
| 1 | Hidden refresh: 0 = on, 1 = off. On is 3 percent faster | S, B |
| 0 | CPU speed: 0 = high, 1 = low. This bit alone changes nothing on the board | S, B |

### 34h to 36h Two RAM areas

Each area is a part of RAM that is not cached, or that is taken out of the address map (B).
No BIOS text names them.

| Register | Area 1 | Area 2 |
| --- | --- | --- |
| Start, address bits 23:16 | `34h` | `35h` |
| Size code | `36h` bits 2:0 | `36h` bits 6:4 |
| RAM off | `36h` bit 3 | `36h` bit 7 |

| Size code | Size |
| --- | --- |
| 0 | No area |
| 1 | 64 KB |
| 2 | 128 KB |
| 3 | 256 KB |
| 4 | 512 KB |
| 5 | 1 MB |
| 6 | 2 MB |
| 7 | 4 MB |

- The start is rounded down to a multiple of the size.
- RAM off = 0: the RAM works as before and is not cached. Seen in base and extended RAM.
- RAM off = 1: reads and writes go to the AT bus. It works on base, shadow, extended and
  relocated RAM. It does not put RAM anywhere.
- The CPU address counts. Relocated RAM is hit at its address above 1 MB, not at `A0000h`.
- FFh and 09h, the AMI values for two type 3 banks, take out the 64 KB at `FF0000h`. With
  16 MB of RAM that looks meant to keep the BIOS ROM visible there (C). The board has 8 MB.

### Other registers

| Register | Known use |
| --- | --- |
| `30h` | Write 0. Bit 7 makes cache hits about 16 percent slower, bit 6 a write followed by a read 2 percent slower with the cache on (B) |
| `31h` | Write 0. Bit 7 freezes the cache, see "Cache" (B). Bits 6:0 have no effect seen |
| `32h` | Write 0. No effect seen, except that 02 with `31h` bit 7 set hides the upper 4 KB of the cache (B) |
| `37h` | Write 0. Bits 3:0 can give wrong data, see "Cache" (B). AMI only reads bit 7. If it is 1, AMI writes 1Ch to index `C0h`. Not needed for a 386 |
| `33h`, `38h`, `39h`, `3Fh` | Not used. No effect of any value seen (B) |

## Timing by CPU speed

The AMI values are what it picks with AUTO Config on. `3Eh` lists bits 6, 5 and 2.

| CPU | `3Dh` 1:0 | AT bus | `3Eh` bits | Read, write |
| --- | --- | --- | --- | --- |
| Up to 25 MHz | 10, SCLK/3 | 8.3 MHz at 25 | 44h | 4 W/S, 2 W/S |
| 33 MHz | 11, SCLK/4 | 8.3 MHz | 44h | 4 W/S, 2 W/S |
| 40 MHz | 00, SCLK/5 | 8 MHz | 44h | 4 W/S, 2 W/S |

MR BIOS picks by the speed of the DRAM (C):

| CPU | DRAM | `3Dh` bit 6 | `3Eh` bits | Read, write |
| --- | --- | --- | --- | --- |
| 37 MHz and up | 80 ns | 1 | 04h | 3 W/S, 2 W/S |
| 37 MHz and up | 60 ns | 1 | 24h | 2 W/S, 2 W/S |
| 27 to 37 MHz | 80 ns | 1 | 24h | 2 W/S, 2 W/S |
| 27 to 37 MHz | 60 ns | 0 | 20h | 2 W/S, 1 W/S |
| Below 27 MHz | 100 ns | 1 | 24h | 2 W/S, 2 W/S |
| Below 27 MHz | 80 ns | 0 | 20h | 2 W/S, 1 W/S |

Start with `3Dh` = 40h and `3Eh` = 46h at 40 MHz. The board runs with that set.

Measured on the board at 40 MHz with the cache off, in KB/s (B):

| `3Eh` | Read, write | RAM read | RAM write | RAM copy |
| --- | --- | --- | --- | --- |
| 46 | 4 W/S, 2 W/S | 6212 | 12380 | 4141 |
| 06 | 3 W/S, 2 W/S | 6773 | 12380 | 4386 |
| 26 | 2 W/S, 2 W/S | 7420 | 12381 | 4659 |
| 22 | 2 W/S, 1 W/S | 7421 | 14836 | 4962 |

| `3Dh` | AT bus clock | ROM read | Port write |
| --- | --- | --- | --- |
| 40 | SCLK/5, 8 MHz | 997 | 1.01 us |
| 43 | SCLK/4, 10 MHz | 1257 | 0.83 us |
| 42 | SCLK/3, 13.3 MHz | 1577 | 0.71 us |
| 41 | SCLK/2, 20 MHz | 2255 | 0.50 us |

A 16-bit VGA card, a CL-GD542x with zero wait states, in KB/s at `A0000h`:

| `3Dh` | AT bus clock | Word read | Word write |
| --- | --- | --- | --- |
| 40 | SCLK/5, 8 MHz | 2322 | 4938 |
| 43 | SCLK/4, 10 MHz | 2603 | 4678 |
| 42 | SCLK/3, 13.3 MHz | 2919 | 5016 |
| 41 | SCLK/2, 20 MHz | 3159 | 7605 |

`3Dh` bits 2, 3 and 5 do not change the speed of this card.

`3Eh` = 26h and 22h passed four passes of a test of the first 640 KB, with the cache off and
on. The bus clocks were tried with a serial and a
VGA card only, so do not go over 8 MHz by default.

## Init order

The chipset keeps its registers when only the CPU is reset. POST can start from
shadow RAM with the cache on, so the first two steps come before anything else.

1. Cache off: clear `31h` bit 7, read 32 KB of RAM, then clear `3Eh` bit 4, with no write in
   between. Without the read, changed data in the cache is lost, such as the warm boot flag at `0472h`.
2. Shadow off: `3Ah` = 00h. The code running here must be the same in ROM and in
   shadow RAM.
3. Write `30h` = 00, `31h` = 00, `36h` = 00, `34h` = 00, `35h` = 00, `37h` = 00, `3Bh` = 01,
   `3Ch` = 03, `3Dh` = 40, `3Eh` = 46. `36h` comes before `34h` and `35h`, or an area with its RAM
   off can move over the code.
4. Start refresh: port `8Fh` = 00, port `43h` = 54h, port `41h` = 12h. Do not change
   the PIT count for slow refresh, `3Dh` bit 7 does it.
5. Wait for the DRAM to wake up. The board ran with a 7 ms wait, then 1024 writes.
6. Size the banks, set `3Ch`, `34h` and `36h`.
7. Test the first 64 KB, then set up a stack.
8. Shadow `F0000h`.
9. Set up the DMA, interrupt and keyboard controllers as on any AT.
10. Shadow the video ROM and any others, then size extended RAM.
11. Set the final `3Dh` and `3Eh` timing, then turn the cache on as in "Cache".

### Warm start with a changed BIOS

A reset of the CPU alone fetches the first instruction at `FFFFF0h` from the ROM, and then reads
`F0000h` from shadow RAM if `3Ah` bit 7 is 1 (B). So a BIOS can be changed in shadow RAM and
started again:

- POST must not write 0 to `3Ah` or `3Ch` when `3Ah` bit 7 is 1 at the start. Keep the bank types
  and go on without the sizing. The reset line and power on clear the bit, and POST then starts
  from the ROM.
- The entry point that the ROM jumps to must hold good code in the changed BIOS too. For a BIOS
  with another entry point, jump to `FFFF:0000` in shadow RAM and do not reset the CPU.
- The changed BIOS has another checksum. Skip the check when it runs from shadow RAM.
- Turn the cache off first, as in step 1.

An AMI BIOS changed in this way ran on the 386SX board (B). POST made the copy and reset the CPU,
and the changed copy started and kept itself.

## Finding the RAM

There are two separate jobs. The chipset must be told the type of each bank, and
then the BIOS must find how much RAM the CPU can reach.

### Bank types

| Type | DRAM depth | 32-bit bank (386DX) | 16-bit bank (386SX) |
| --- | --- | --- | --- |
| 0 | Empty | 0 | 0 |
| 1 | 256K | 1 MB | 512 KB |
| 2 | 1M | 4 MB | 2 MB |
| 3 | 4M | 16 MB | 8 MB |

The 16-bit sizes are measured (B). The type of a bank sets how much address space it takes, with
or without chips in it. MR BIOS counts 1, 4 and 16 MB per bank, so it was written for a 32-bit
bus.

- The banks follow each other from address 0 in the order 0, 1, 2, 3 (B, for banks 0 and 1).
- `3Ch` = FFh, all four banks type 3, turned all RAM off on the 386SX board (B).

### Sizing a bank

Set one bank to type 3 and all others to 0. The bank then answers at address 0, and
address lines that its chips lack show up as aliases. Use no stack and no RAM
variables. Cache and shadow must be off, `34h` and `36h` must be 0.

1. Write `3Ch` = 3 shifted left by twice the bank number.
2. Write 55AAh to address 0 and AA55h to address 4. Read both back. If either is
   wrong, the bank is empty: type 0.
3. Write the same pair to 1800h and 1804h, after clearing 0 and 4. If the pair
   shows up at 0 and 4, the bank is type 1.
4. Clear 0 and 4 again and do the same with 1000h and 1004h. If the pair shows up at 0
   and 4, the bank is type 2.
5. Otherwise it is type 3.
6. After all four banks, write the four types to `3Ch`.
7. If banks 0 and 1 are both type 3, write `34h` = FFh and `36h` = 09h.

The two words 4 bytes apart keep a floating bus from passing as RAM. A bank can be
empty below a full one. The board has bank 0 empty and bank 1 at type 3, `3Ch` = 0Ch.

`dram_size` in `mx_example.asm` does all of this.

### Relocated RAM

The chipset moves RAM behind `A0000h` to `FFFFFh` to the top of extended RAM when shadow RAM
does not use it (B). The order is `A0000h`, `B0000h`, `C0000h`, `D0000h`, `E0000h`, `F0000h`.
Only `3Ah` with bit 7 set takes RAM away from the top. On the 386SX board, one 8 MB bank,
measured for all 256 values:

| Blocks shadowed, with bit 7 set | Extended RAM | End | Relocated |
| --- | --- | --- | --- |
| Bit 7 is 0 | 7552 KB | `85FFFFh` | 384 KB |
| `F0000h` only | 7488 KB | `84FFFFh` | 320 KB |
| And any of `C0000h` to `CFFFFh` | 7424 KB | `83FFFFh` | 256 KB |
| And any of `E0000h` to `EFFFFh` | 7424 KB | `83FFFFh` | 256 KB |
| And any of `D0000h` to `DFFFFh` | 7360 KB | `82FFFFh` | 192 KB |
| And any of C and D, not E | 7360 KB | `82FFFFh` | 192 KB |
| And any of D and E, not C | 7360 KB | `82FFFFh` | 192 KB |
| And any of C and E | 7296 KB | `81FFFFh` | 128 KB |

- One 32 KB block takes away its whole 64 KB. The other half is then lost.
- With D shadowed and not E, the RAM of `E0000h` is lost, or it moves down to fill the place
  of C when C is shadowed too. C shadowed and not D moves `E0000h` down in the same way.
- Shadowing only the system BIOS and the video BIOS (`3Ah` = 83h) leaves 256 KB.
- The RAM of `A0000h` and `B0000h` is never lost.

It depends on the total of the bank sizes too. The board has chips in bank 1 only, so this
comes from the address map for all values of `3Ch`:

- It is there only when the total is a whole number of MB and less than 16 MB. An odd
  number of type 1 banks on a 386SX gives none.
- When the first bank in use is type 1, the relocated RAM was the same RAM as `20000h` to
  `7FFFFh`. Two 512 KB banks may act like that. The chip seems to count with the 32-bit
  sizes here. RAM sizing has to check for it, and must not use this RAM.

More notes:

- No register turns it on or off. `34h` to `36h` can take it out of the map.
- With no shadow RAM, MR BIOS counts 384 KB of relocated RAM. It counts less with
  shadow RAM on, and none when the banks add up to 32 MB or more by its 32-bit sizes.
- Its amounts with shadow RAM on are not reliable. The code tests the `F0000h` blocks
  twice and never the `E0000h` blocks, which looks like a bug. It gets 256 KB with only
  `F0000h` shadowed. The board has 320 KB then.
- AMI sizes extended RAM first and shadows the blocks from `C8000h` later. No second
  sizing was found, so AMI does not expect these blocks to change the size.
- To be safe, set `3Ah` for good before you size extended RAM, or size it again
  afterwards.

### Base and extended RAM

AMI does not calculate the sizes from `3Ch`. It probes, and so should a new BIOS.

1. Probe base RAM in 64 KB blocks up to `9FFFFh`. Do not assume 640 KB, a single type 1
   bank may be only 512 KB.
2. Set the final shadow blocks in `3Ah`. Keep the cache off.
3. Turn A20 on and enter protected mode, or use unreal mode.
4. For each 64 KB block from `100000h`: save a dword, write a pattern, write another
   pattern to a different address so the bus does not hold the first, and read back.
5. Check that base RAM did not change, with a marker in each 64 KB block and not only at
   address 0. Relocated RAM can be the same RAM as `20000h` to `7FFFFh`.
6. Stop at the first block that fails, or below the BIOS ROM at the top of the
   address space, `FF0000h` on a 386SX.
7. Write a word to every block before you read any back if you want to find aliases
   between blocks.
8. Turn A20 off again if the BIOS boots with it off.

Trust the probe. Only a board with one bank of chips is measured.

| CMOS | Content |
| --- | --- |
| `15h`, `16h` | Base RAM in KB, 0280h for 640 KB |
| `17h`, `18h` | Extended RAM in KB, as set up |
| `30h`, `31h` | Extended RAM in KB, as found by POST. INT 15h AH=88h returns it |

The low byte comes first. `17h` and `18h` are inside the CMOS checksum, `30h` and
`31h` are not.

## Shadow RAM

This order works on the board for `F0000h`:

1. Cache and interrupts off.
2. Copy the ROM to normal RAM, such as `30000h`, and jump there.
3. `3Ah` = C0h: reads and writes go to shadow RAM.
4. Copy the 64 KB back to `F0000h` and compare. If it differs, set `3Ah` = 00h and go
   on from ROM.
5. Jump to `F0000h` and set `3Ah` = 80h: shadow RAM is read only.

For another block, copy the ROM to normal RAM, set the bit of the block and bit 6,
copy it back, and clear bit 6.

- The BIOS can change its own copy at any time: `3Ah` = C0h, write, `3Ah` = 80h (B). Keep the
  bits of the other blocks, and have the cache off.
- There is no RAM at `A0000h` to `BFFFFh` with any setting found (B). No BIOS seen does it. On
  the board, without a video card, all values of `3Ch` and 140000 random mixes of the other
  registers were tried. `3Bh` bit 4 was left out, because it hangs the board.
- `F0000h` is cached once it is in shadow RAM (B). To keep a part of RAM out of the cache, use
  `34h` to `36h`.
- AMI leaves bit 6 at 1 when only the system and video BIOS are shadowed. This looks
  like an oversight. Clear it.

Time to read the same 4 KB at `FC000h` four times at 40 MHz, with `3Dh` = 40h and wait
states 44h. The 4 KB fit in the cache, so the last line is a best case:

| Source | PIT ticks |
| --- | --- |
| ROM | 19298 |
| Shadow RAM | 3091 |
| Shadow RAM, cache on | 1913 |

## Cache

8 KB, on the chip, `3Eh` bit 4. Reads of a block that fits run at 12200 KB/s on the board,
against 6200 with the cache off (B).

> **Warning.** The cache is write-back (B). A write to a line in the cache stays there, and RAM
> keeps the old data. Clearing `3Eh` bit 4 alone throws the changed data away, the stack
> included. In a test of 2048 changed words, 2044 were lost.

- On: interrupts off, let an area of `34h` to `36h` keep the 64 KB with the running code out of the
  cache, set `3Eh` bit 4, read 32 KB of RAM from outside the area to replace old lines, then turn the
  area off. Write nothing to RAM before the read is over, not even to the stack. Without the read the
  board hangs (B). For code at `F0000h` the area is `35h` = 0Fh with `36h` bits 6:4 = 1.
- The area is needed when the code runs from RAM, shadow RAM included. Without it the CPU can crash
  right after the write to `3Eh`, at some addresses of the code and not at others. That was seen in
  both modes. In direct mapped mode it is rare: one test of 20000 switches had none. `31h` bit 7
  during the switch does not cure it. With the area, 20000 switches from 2500 addresses, half of
  them in each mode, lost nothing (B).
- Off: interrupts off, clear `31h` bit 7, read 32 KB of RAM that no area keeps out of the cache, then
  clear bit 4. No write may come in between, not even to the stack. No word of 2048 was lost (B).
  The read pushes the changed lines out to RAM. No flush command was found.
- Lines stay in the cache while it is off, and hit again when it goes on (B).
- Turn it off in this way before you change `3Ah`, `3Ch` or `37h`. A test that changed `3Ah` with
  the cache on hung the board three times (B).
- A write to an address that is not in the cache goes to RAM and does not fill a line (B).
- DMA writes are safe. A DMA write to RAM also showed up in reads with the line in the cache, and
  changed bytes next to it were kept (B). DMA reads of changed data have not been tried.
- Bit 7 = 0 is direct mapped: two addresses 8 KB apart push each other out. Bit 7 = 1 is two
  way: two such addresses both stay, a third pushes one out (B).
- `31h` bit 7 = 1 freezes the contents (B). Lines in the cache still hit and take writes. Nothing
  new comes in, and all else goes to RAM. A write to a line that was unchanged is lost later:
  the chip does not mark the line as changed, and RAM never gets it. All of 2048 bytes were lost
  that way (B). No use for it was found.
- `37h` bits 3:0 = 0 is the only safe value. From a program in ROM, 1 and 4 to 7 seemed to cache
  only addresses with A12 = 1, and 2, 3 and 8 to Fh only those with A12 = 0. But from RAM in two
  way mode 3 and 4 changed no read speed, 1 and 2 gave wrong data, and 4 in direct mapped mode
  did too (B).
- To test it, write a pattern to a block of 4 KB and check it twice. The second pass
  reads from the cache. A block over 8 KB pushes its own lines out and tests only RAM.

## A20 and CPU speed

- A20 through the keyboard controller works: command D1h, then DDh for off or DFh
  for on. DDh was used on the board.
- On the board that works only with `3Bh` bit 1 = 1, as MR BIOS sets it (B). With bit 1 = 0, as
  AMI sets it, A20 stays on and the commands do nothing. Then addresses over 1 MB do not
  wrap for real mode programs.
- Commands DDh and DFh alone to port `64h` did not change A20 (B).
- Port `92h` exists only in the later 0.8 um silicon, says the MR BIOS release note.
  The 1.0 um silicon does not have it. Do not depend on it. On the board it reads 01 after any
  write tried and did not turn A20 off (B).
- A20 is on after a reset of the board (B).
- A reset of the CPU alone, command FEh to port `64h`, keeps the registers and RAM (B).
- `3Eh` bit 0 is the low speed by its name. On the board it changed nothing, and neither did the
  AMI keyboard controller commands BCh and B4h (B). So the board has no turbo switch in software.
- To slow a program down, turn the cache off. Mixed code then ran at 39 percent of full speed.
  `30h` bit 7 alone gave 82 percent (B). The PIT count of timer 1 slows RAM a little more: 6 in
  place of 18, with hidden refresh off, cost 9 percent, and 4 crashed the board (B).

## Reading the reset values

`reset_dump` in `mx_example.asm` copies `30h` to `3Fh` to CMOS `60h` to `6Fh`. It needs
no RAM, but it does need a 128-byte CMOS. Call it at the reset vector, before the first
chipset write, and show the 16 bytes later in POST. Only a cold power-on gives the
reset values, so it does nothing when port `64h` bit 2 says the keyboard controller was
already set up.

> **Warning.** The 386SX board has a 64-byte CMOS, and `40h` to `7Fh` are a copy of `00h` to
> `3Fh` (B). `reset_dump` would overwrite `20h` to `2Fh` there, which hold setup data and the
> checksum. Do not call it on that board.

<!-- same page -->

## Bits with no effect

These change neither the address map nor the speed on the board (B):

- `30h` bits 5:0 and `31h` bits 6:0
- `33h`, `38h`, `39h` and `3Fh`
- `3Bh` bits 7:6, 3:2 and 0
- `3Dh` bits 6 and 2, `3Eh` bits 3 and 0

<!-- same page -->

## Example code

`mx_example.asm` is new code in UASM or JWasm syntax, 8086 instructions only.

| Routine | Does |
| --- | --- |
| `reset_dump` | Saves the reset values. No RAM or stack |
| `dram_size` | Finds the bank types, sets `3Ch`, `34h` and `36h`. No RAM or stack |
| `shadow_bios` | Moves `F0000h` to shadow RAM and checks the copy. CF = 1 if bad |
| `cache_on` | Turns the cache on and replaces old lines |
| `cache_off` | Sends changed data to RAM and turns the cache off |
| `warm_start` | Keeps a changed BIOS in shadow RAM after a CPU reset. CF = 1 then. No RAM or stack |

`cache_on` has to run outside `10000h` to `1FFFFh`, where it reads, and needs area 2 to be free.
`reset_dump` and `warm_start` have not run on the board. The other four have.
