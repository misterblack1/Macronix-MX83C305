"""Build the AMI BIOS with more chipset options for the MX83C305 386SX board.

  python build_ami386.py [STOCK]

STOCK is a dump of AMI BIOS 30-0000-001277-00101111-060692-MXIC, stock.bin in this
folder if it is left out. Writes ami_mx_ext.bin in this folder. Needs NASM.

The setup table of this BIOS has records for options that do nothing on this
board. Five of them become new options, and one hidden option is shown. POST also
gets a warm start that keeps a changed BIOS in shadow RAM, and it flushes the cache
before it turns it off. The code is in ami_mx.asm.
"""

import hashlib
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
STOCK = os.path.join(HERE, "stock.bin")
NASM = "nasm"
SOURCE = os.path.join(HERE, "ami_mx.asm")
OUT = os.path.join(HERE, "ami_mx_ext.bin")
STOCK_SHA1 = "e76db9679bb1505281a5937e8ea0cd19e760327f"

CODE = 0xCF40
ENTRIES = 14                # Jumps of 3 bytes at the start of the code
(TIMING, PROTECT, SCREEN, COLORS, BRIGHT_AL, BRIGHT_BL, CACHE_OFF, KEEP_SHADOW,
 CHECKSUM, INIT, SIZING, FINAL, OPEN, CLOSE) = range(CODE, CODE + 3 * ENTRIES, 3)
NAME_SIZE = 27
SHOW = 0x80
DISABLED, ENABLED = 1, 2    # Numbers in the list of choices

# Each record is a name, a zero, the CMOS address, the mask, a flag byte, the
# number of choices and the choices. A record keeps its size. The flag byte is 0,
# or the number of a routine that supplies the choices.
RECORDS = [
    # Address, old name, new name, CMOS address, mask, choices
    (0xB62E, "Mouse Support Option", "Shadow RAM Write Protect",
     0x11, 0x80, [DISABLED, ENABLED]),
    (0xB7B7, "Weitek Processor", "AT Bus Clock SCLK/1",
     0x34, 0x80, [DISABLED, ENABLED]),
    (0xB881, "Fast Gate A20 Option", "Slow Refresh (120 us)",
     0x2D, 0x02, [DISABLED, ENABLED]),
    (0xB8A3, "Turbo Switch Function", "DRAM Extra Wait State",
     0x2D, 0x01, [DISABLED, ENABLED]),
    (0xB9FD, "Video ROM Shadow", "AT Bus Extra Wait States",
     0x13, 0x03, [DISABLED, 0, 0, ENABLED]),
    (0xBA63, "BYPASS AUTO_BUS Function", "Manual Bus Clock With AUTO",
     0x34, 0x10, [DISABLED, ENABLED]),
]
# Records that only get a better name.
RENAMED = [(0xBAA7, "Cas Read Wait State", "CAS Read Wait State"),
           (0xBACB, "Cas Write Wait State", "CAS Write Wait State"),
           (0xBAED, "At Bus Clk", "AT Bus Clock")]
# Options taken out of the setup. The BIOS reads them from the CMOS, which may
# still say enabled, so each place that uses one gets a fixed 0 instead.
# These two have no room for a list of choices, so they cannot be used again. The
# record of the Weitek option is in RECORDS.
REMOVED = [(0xB861, "Internal Cache Memory", 0x2D),
           (0xBA21, "BootSector Virus Protection", 0x34)]
OPTION = 0x8300
OPTION_CALLS = [0x1C08, 0x2058,     # Internal cache
                0x8927,             # Weitek
                0xA60A]             # Boot sector, in the disk write routine
CACHE_TEST = 0x1FB4                 # TEST AL,04h after a read of CMOS 2Dh
# Table of defaults: CMOS address, mask, BIOS default, power-on default. The
# three options are off in both columns, so loading defaults clears them. Bit 1 of
# 36h turns hidden refresh off.
DEFAULTS = [(0x8744, "2DFF1D71", "2DFF1971"),
            (0x874C, "34FF0000", "34FF0000"),
            (0x8754, "36FF8404", "36FF8606")]
# Color set 3 of the setup becomes gray on blue everywhere. Its selection bar is
# white, which needs blinking off, so nothing may ask for blinking text.
SCREEN_BYTES = [(0x4A6B, "17707017", "17171717"),   # Color set 3
                (0x4CD5, "800E9FE180", "800E9FE100"),   # Text that would blink
                (0x4C63, "2488", "2408"),   # Kept bits when the colors change
                (0x4B38, "B021", "B001"),   # CGA mode register, screen off
                (0x4B47, "B029", "B009")]   # CGA mode register, screen on
MESSAGE = 0x8150
MESSAGE_OLD = b"01/07/1993"
MESSAGE_NEW = b"01/07/1993  More MX83C305 setup options, 01/01/2027"
# Places in POST that jump or call to the new code: address, old bytes, new first
# byte, entry. The rest of the old bytes becomes NOP.
JUMP, CALL = b"\xE9", b"\xE8"
POST_HOOKS = [(0x8BA5, "B83E3E", JUMP, CACHE_OFF),
              (0x88B5, "E91C03", JUMP, KEEP_SHADOW),    # Was: 3Ah = 0
              (0xCC2D, "BD0900E97228", JUMP, CHECKSUM),
              (0x1A4E, "E9B902", JUMP, INIT),
              (0x1D61, "B8033C86E0", JUMP, SIZING),
              (0x160D, "E83A06", CALL, FINAL),
              (0x17B2, "E8EF03", CALL, OPEN),
              (0x17E7, "E8C803", CALL, CLOSE)]


def word_sum(data):
    return sum(data[i] | data[i + 1] << 8 for i in range(0, len(data), 2)) & 0xFFFF


def replace(rom, at, old, new):
    if rom[at:at + len(old)] != old or len(old) != len(new):
        sys.exit(f"Unexpected bytes at {at:04X}h")
    rom[at:at + len(new)] = new


def call(at, target):
    return b"\xE8" + (target - at - 3 & 0xFFFF).to_bytes(2, "little")


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else STOCK
    try:
        with open(path, "rb") as f:
            stock = f.read()
    except OSError as e:
        sys.exit(f"Cannot read the stock BIOS: {e}")
    if hashlib.sha1(stock).hexdigest() != STOCK_SHA1:
        sys.exit("This is not the BIOS that the addresses were taken from")
    rom = bytearray(stock)

    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "code.bin")
        subprocess.run([NASM, "-f", "bin", "-o", path, SOURCE], check=True)
        with open(path, "rb") as f:
            code = f.read()
    if any(code[i] != 0xE9 for i in range(0, 3 * ENTRIES, 3)):
        sys.exit("The entry jumps must be 3 bytes each")
    replace(rom, CODE, bytes(len(code)), code)

    # The CMOS read for the I/O recovery time.
    replace(rom, 0x1B2A, call(0x1B2A, 0xEE94), call(0x1B2A, TIMING))
    # AND AL,BFh and an exchange of AL and AH, in the two routines that turn
    # writes to shadow RAM off.
    replace(rom, 0x1FA7, bytes.fromhex("24BF86C4"), call(0x1FA7, PROTECT) + b"\x90")
    replace(rom, 0x1BB8, bytes.fromhex("24BF86E0"), call(0x1BB8, PROTECT) + b"\x90")

    replace(rom, 0x3105, call(0x3105, 0x4A9F), call(0x3105, SCREEN))
    # POP DI, POP SI and RET become a jump.
    replace(rom, 0x4B22, bytes.fromhex("5F5EC3"),
            b"\xE9" + call(0x4B22, COLORS)[1:])
    replace(rom, 0x4CCC, bytes.fromhex("0A061E4A"), call(0x4CCC, BRIGHT_AL) + b"\x90")
    replace(rom, 0x08C8, bytes.fromhex("0A1E1E4A"), call(0x08C8, BRIGHT_BL) + b"\x90")
    for at, old, first, entry in POST_HOOKS:
        old = bytes.fromhex(old)
        replace(rom, at, old, (first + call(at, entry)[1:]).ljust(len(old), b"\x90"))
    for at, old, new in SCREEN_BYTES:
        replace(rom, at, bytes.fromhex(old), bytes.fromhex(new))

    for at, old, new, cmos, mask, choices in RECORDS:
        old_name = old.ljust(NAME_SIZE).encode("ascii")
        new_name = new.ljust(NAME_SIZE).encode("ascii")
        replace(rom, at, old_name, new_name)
        head = at + NAME_SIZE + 1
        if rom[at + NAME_SIZE] or rom[head + 2] or rom[head + 3] != len(choices):
            sys.exit(f"Unexpected record at {at:04X}h")
        rom[head:head + 2] = bytes([cmos | SHOW, mask])
        rom[head + 4:head + 4 + len(choices)] = bytes(choices)
    for at, old, new in RENAMED:
        replace(rom, at, old.ljust(NAME_SIZE).encode("ascii") + b"\0",
                new.ljust(NAME_SIZE).encode("ascii") + b"\0")
    for at, name, cmos in REMOVED:
        old = name.ljust(NAME_SIZE).encode("ascii") + bytes([0, cmos | SHOW])
        replace(rom, at, old, old[:-1] + bytes([cmos]))
    for at in OPTION_CALLS:
        replace(rom, at, call(at, OPTION), bytes.fromhex("30C090"))  # XOR AL,AL
    replace(rom, CACHE_TEST, bytes.fromhex("A804"), bytes.fromhex("A800"))
    for at, old, new in DEFAULTS:
        replace(rom, at, bytes.fromhex(old), bytes.fromhex(new))
    replace(rom, MESSAGE, MESSAGE_OLD.ljust(len(MESSAGE_NEW)), MESSAGE_NEW)

    # The BIOS adds up all words and wants 0. Each half keeps its old sum.
    for start, spare in ((0, 0x7FFE), (0x8000, 0xDFFE)):
        half = slice(start, start + 0x8000)
        fix = word_sum(stock[half]) - word_sum(rom[half]) & 0xFFFF
        replace(rom, spare, bytes(2), fix.to_bytes(2, "little"))
    assert word_sum(rom) == 0 and len(rom) == 0x10000

    with open(OUT, "wb") as f:
        f.write(rom)
    changed = sum(a != b for a, b in zip(rom, stock))
    print(f"{OUT}: {len(code)} bytes of code, {changed} bytes changed, "
          f"SHA1 {hashlib.sha1(rom).hexdigest()}")


if __name__ == "__main__":
    main()
