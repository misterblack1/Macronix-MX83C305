/* MXCTL controls the Macronix MX83C305 chipset of a 386SX or 386DX board from DOS:
   cache, wait states, bus clock, refresh, shadow RAM, and the BIOS in shadow RAM.
   The registers are in MX83C305_Datasheet.md. */

#include <conio.h>
#include <ctype.h>
#include <dos.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION "1.0"
#define TICKS 1193182UL
#define BUS_LIMIT 170           /* Fastest AT bus with no FORCE, in 0.1 MHz */
#define REFRESH_LEAST 6         /* The board crashed with 4 */
#define REFRESH_NORMAL 18
#define MAX_WORDS 64

extern unsigned __cdecl mx_get(unsigned reg);
extern void __cdecl mx_apply(unsigned char *values, unsigned mask);
extern int __cdecl mx_shadow(unsigned value);
extern int __cdecl mx_write(unsigned to_seg, unsigned to, unsigned from_seg,
                            unsigned bytes);
extern unsigned __cdecl mx_time(unsigned kind, unsigned count, unsigned segment,
                                unsigned passes);
extern void __cdecl mx_reboot(unsigned how);

enum { T_READ, T_WRITE, T_DIV16, T_DIV32, T_PORT, T_CODE };

extern unsigned machine_status(void);
#pragma aux machine_status = ".286" "smsw ax" value [ax];

static unsigned char now[16], want[16];
static unsigned changed;                /* Registers that a raw REG option named */
static int force, v86, refresh_count;
static int show_bench;
static char *save_name, *bios_save, *bios_load, *bios_poke, *bios_boot;

static const int bus_divider[4] = { 5, 2, 3, 4 };
static const int read_waits[4] = { 3, 2, 4, 0 };

#define R(reg) want[(reg) - 0x30]

static void fail(const char *text, const char *detail)
{
    printf("MXCTL: %s%s\nNothing was changed.\n", text, detail);
    exit(1);
}

static void bits(unsigned reg, unsigned mask, unsigned value)
{
    R(reg) = (unsigned char)(R(reg) & ~mask | value);
}

/* HARDWARE: */

static int is_386(void)
{
    unsigned flags = 0;

    _asm {
        pushf
        pop ax
        and ax, 0FFFh
        push ax
        popf
        pushf
        pop ax
        and ax, 0F000h
        cmp ax, 0F000h
        mov ax, 0
        je old
        pushf
        pop ax
        or ax, 7000h
        push ax
        popf
        pushf
        pop ax
        and ax, 7000h
    old:
        mov flags, ax
    }
    return flags != 0;
}

/* 33h shows the register that was read before it, and no index below 30h answers. */
static int chipset_found(void)
{
    unsigned a = mx_get(0x3C), b = mx_get(0x33);
    unsigned c = mx_get(0x3D), d = mx_get(0x33);

    return a == b && c == d && (mx_get(0x37) & 0xE0) == 0x60
           && mx_get(0x20) == 0xFF;
}

static unsigned work_segment(void)
{
    static unsigned segment;

    if (!segment && _dos_allocmem(0x1000, &segment))
        fail("Needs 64 KB of free memory.", "");
    return segment;
}

/* A DIV by a dword takes 16 clocks more than one by a word, on a 386 and a 486. */
static unsigned cpu_mhz10(void)
{
    unsigned a = mx_time(T_DIV16, 100, work_segment(), 1);
    unsigned b = mx_time(T_DIV32, 100, work_segment(), 1);

    if (b <= a)
        return 0;
    return (unsigned)(16UL * 1600 * (TICKS / 1000) / (b - a) / 100);
}

/* Timer 1 counts down from the value that sets the refresh rate. */
static int refresh_now(void)
{
    int most = 0, n, i;

    for (i = 0; i < 2000; i++) {
        n = inp(0x41);
        if (n > most)
            most = n;
    }
    return most;
}

/* SHOW: */

static const char *on_off(int on)
{
    return on ? "On" : "Off";
}

static void show_area(int n)
{
    unsigned code = now[6] >> 4 * n & 15, size = code & 7;

    printf("  Area %d             ", n + 1);
    if (!size)
        printf("Off\n");
    else
        printf("%lu KB at %02X0000, %s\n", 32UL << size,
               now[4 + n] & ~((1 << (size - 1)) - 1) & 0xFF,
               code & 8 ? "RAM off" : "not cached");
}

static void show(void)
{
    unsigned e = now[14], d = now[13], a = now[10], n, mhz = cpu_mhz10();
    int divider = now[11] & 0x20 ? 1 : bus_divider[d & 3];
    static const char *const modes[4] = {
        "ROM, no shadow RAM", "WO, reads from ROM, writes to RAM",
        "RO, write protected", "RW, reads and writes" };

    printf("\nSPEED\n");
    printf("  CPU                %u.%u MHz\n", mhz / 10, mhz % 10);
    printf("  CACHE              %s, %s%s\n", on_off(e & 0x10),
           e & 0x80 ? "two way" : "direct mapped", now[1] & 0x80 ? ", frozen" : "");
    printf("  HITS               %s\n", now[0] & 0x80 ? "Slow" : "Normal");
    printf("  READ, WRITE        %d and %d wait states\n", read_waits[e >> 5 & 3],
           e & 4 ? 2 : 1);
    printf("  REFRESH            %s, timer %d, slow DRAM refresh %s\n",
           e & 2 ? "Normal" : "Hidden", refresh_now(), on_off(d & 0x80));
    printf("AT BUS\n");
    printf("  BUS                CPU clock / %d = %u.%u MHz\n", divider,
           mhz / divider / 10, mhz / divider % 10);
    printf("  BUSWAIT, IODELAY   %s, %s\n", on_off(d & 8), on_off(d & 0x20));
    printf("MEMORY\n");
    printf("  SHADOW             %s\n", modes[a >> 6]);
    printf("  Blocks             ");
    for (n = 0; n < 6; n++)
        if (a >> n & 1)
            printf("%04X ", 0xC000 + 0x800 * n);
    printf("%s\n", a & 0x80 ? "F000" : a & 0x3F ? "" : "None");
    show_area(0);
    show_area(1);
    printf("  A20                %s\n", now[11] & 2 ? "Keyboard controller" : "Always on");
    printf("REGISTERS\n ");
    for (n = 0; n < 16; n++)
        if (n != 3 && n != 8 && n != 9 && n != 15)
            printf(" %02X=%02X", 0x30 + n, now[n]);
    printf("\n");
}

static unsigned long rate(unsigned long bytes, unsigned ticks)
{
    return ticks ? bytes * (TICKS / 1024) / ticks : 0;
}

static void bench(void)
{
    unsigned s = work_segment(), code, mhz = cpu_mhz10();

    mx_time(T_WRITE, 0x2000, s, 1);
    mx_time(T_CODE, 1000, s, 1);
    code = mx_time(T_CODE, 1000, s, 1);
    printf("\n  CPU clock          %u.%u MHz\n", mhz / 10, mhz % 10);
    printf("  RAM read           %lu KB/s\n",
           rate(16384, mx_time(T_READ, 0x2000, s, 1)));
    printf("  RAM write          %lu KB/s\n",
           rate(16384, mx_time(T_WRITE, 0x2000, s, 1)));
    mx_time(T_READ, 0x800, s, 1);
    printf("  Read, 4 KB again   %lu KB/s\n",
           rate(32768, mx_time(T_READ, 0x800, s, 8)));
    printf("  Mixed code         %lu loops/s\n", code ? 1000 * TICKS / code : 0);
    printf("  Port write         %lu ns\n",
           mx_time(T_PORT, 1000, s, 1) * 1000UL / (TICKS / 1000));
}

/* OPTIONS: */

static int pick(const char *name, const char *value, const char *list)
{
    int n = 0;
    const char *end;
    size_t size = strlen(value);

    while (*list) {
        end = strchr(list, ' ');
        if (!end)
            end = list + strlen(list);
        if ((size_t)(end - list) == size && !memcmp(list, value, size))
            return n;
        n++;
        list = *end ? end + 1 : end;
    }
    printf("MXCTL: %s does not take \"%s\".\nNothing was changed.\n", name, value);
    exit(1);
    return 0;
}

static unsigned long hex(const char *text, unsigned long most)
{
    char *end;
    unsigned long value = strtoul(text, &end, 16);

    if (!*text || *end || value > most)
        fail("Not a hex number in range: ", text);
    return value;
}

/* 1,400000,1M */
static void area(char *value, int ram_off)
{
    static const char sizes[] = "64K 128K 256K 512K 1M 2M 4M";
    char *start = strchr(value, ','), *size;
    unsigned long at;
    int n, code;

    if (start)
        *start++ = 0;
    n = pick("An area", value, "1 2");
    if (!start)
        fail("An area needs a start and a size, or OFF: 1,400000,1M", "");
    if (!strcmp(start, "OFF")) {
        bits(0x36, 15 << 4 * n, 0);
        R(0x34 + n) = 0;
        return;
    }
    size = strchr(start, ',');
    if (!size)
        fail("An area needs a size, 64K to 4M: 1,400000,1M", "");
    *size++ = 0;
    code = pick("The size", size, sizes) + 1;
    at = hex(start, 0xFFFFFFUL);
    if (at & (0x8000UL << code) - 1)
        fail("The start must be a multiple of the size: ", start);
    R(0x34 + n) = (unsigned char)(at >> 16);
    bits(0x36, 15 << 4 * n, (code | (ram_off ? 8 : 0)) << 4 * n);
}

static void shadow(char *value)
{
    char *state = strchr(value, ',');
    unsigned long segment;

    if (!state) {
        static const unsigned char modes[4] = { 0x00, 0x40, 0x80, 0xC0 };
        bits(0x3A, 0xC0, modes[pick("SHADOW", value, "OFF WO RO RW")]);
        return;
    }
    *state++ = 0;
    segment = hex(value, 0xE800);
    if (segment < 0xC000 || segment & 0x7FF)
        fail("A shadow block is C000, C800, D000, D800, E000 or E800, not ", value);
    bits(0x3A, 1 << (unsigned)(segment - 0xC000 >> 11),
         pick("A shadow block", state, "OFF ON") << (unsigned)(segment - 0xC000 >> 11));
}

/* Each level is slower than the one above it on the 40 MHz board. */
static void speed(const char *value)
{
    int level = pick("SPEED", value, "1 2 3 4") + 1;

    bits(0x3E, 0x90, level > 2 ? 0x90 : 0x80);
    bits(0x30, 0x80, level == 3 ? 0x80 : 0);
    bits(0x37, 0x0F, 0);
    bits(0x31, 0x80, 0);
    bits(0x3E, 0x02, level == 1 ? 2 : 0);
    refresh_count = level == 1 ? REFRESH_LEAST : REFRESH_NORMAL;
    if (level == 1)
        bits(0x3E, 0x64, 0x44);
}

static void usage(void)
{
    printf(
"MXCTL " VERSION ", control of the MX83C305 chipset\n\n"
"  MXCTL                   Show all settings\n"
"  MXCTL NAME=VALUE ...    Change settings, all at once\n\n"
"SPEED=1..4                1 slowest, 4 fastest. Changes the cache and refresh\n"
"CACHE=ON|OFF|2WAY|DIRECT\n"
"HITS=NORMAL|SLOW          Extra delay for cache hits\n"
"READ=2|3|4  WRITE=1|2     RAM wait states\n"
"REFRESH=HIDDEN|NORMAL|6..18  18 is normal, less is slower\n"
"SLOWREF=ON|OFF            120 us refresh, for slow refresh DRAM only\n"
"BUS=1|2|3|4|5             AT bus = CPU clock / N\n"
"BUSWAIT=ON|OFF  IODELAY=ON|OFF\n");
    printf(
"SHADOW=RO|RW|WO|OFF       Protected, writable, write only, not used\n"
"SHADOW=D000,ON            One 32 KB block, C000 to E800\n"
"NOCACHE=1,400000,1M       Area 1 or 2, start, size 64K to 4M, or 1,OFF\n"
"RAMOFF=1,400000,64K       The same, and the AT bus answers there\n"
"A20=KBC|ON  REG3D=40      REGnn sets a whole register\n"
"BENCH                     Measure after the changes\n"
"SAVE=FILE   @FILE         Write the settings to a file, use them\n"
"BIOSSAVE=FILE             Write F0000-FFFFF to a file\n"
"BIOSLOAD=FILE             Put a 64 KB BIOS in shadow RAM\n"
"BIOSPOKE=E000,90,90       Change bytes of the BIOS in shadow RAM\n"
"BOOT=WARM|JUMP            Start the BIOS that is in shadow RAM\n"
"FORCE                     Allow settings that can crash the machine\n");
    exit(0);
}

static void option(char *word);

static void option_file(const char *name)
{
    FILE *f = fopen(name, "r");
    static char text[1024];
    char *word, *words[MAX_WORDS];
    int count = 0, i;
    size_t size;

    if (!f)
        fail("Cannot open ", name);
    size = fread(text, 1, sizeof text - 1, f);
    text[size] = 0;
    fclose(f);
    for (word = strtok(text, " \t\r\n"); word; word = strtok(NULL, " \t\r\n")) {
        if (*word == '@' || count == MAX_WORDS)
            fail("Too much in the file ", name);
        words[count++] = word;
    }
    for (i = 0; i < count; i++)
        option(words[i]);
}

static void option(char *word)
{
    char *v;
    unsigned reg;
    int n;

    if (*word == '@') {
        option_file(word + 1);
        return;
    }
    strupr(word);
    if (!strcmp(word, "/?") || !strcmp(word, "HELP") || !strcmp(word, "-?"))
        usage();
    if (!strcmp(word, "FORCE")) {
        force = 1;
        return;
    }
    if (!strcmp(word, "BENCH")) {
        show_bench = 1;
        return;
    }
    v = strchr(word, '=');
    if (!v)
        fail("Unknown option. MXCTL /? lists them: ", word);
    *v++ = 0;
    if (!strcmp(word, "CACHE")) {
        n = pick(word, v, "OFF ON DIRECT 2WAY");
        if (n < 2)
            bits(0x3E, 0x10, n << 4);
        else
            bits(0x3E, 0x80, (n & 1) << 7);
    } else if (!strcmp(word, "SPEED"))
        speed(v);
    else if (!strcmp(word, "HITS"))
        bits(0x30, 0x80, pick(word, v, "NORMAL SLOW") << 7);
    else if (!strcmp(word, "READ")) {
        static const unsigned char code[3] = { 0x20, 0x00, 0x40 };
        bits(0x3E, 0x60, code[pick(word, v, "2 3 4")]);
    } else if (!strcmp(word, "WRITE"))
        bits(0x3E, 0x04, pick(word, v, "1 2") << 2);
    else if (!strcmp(word, "REFRESH")) {
        if (isdigit(*v)) {
            refresh_count = atoi(v);
            if (refresh_count < REFRESH_LEAST || refresh_count > REFRESH_NORMAL)
                fail("The refresh count is 6 to 18, not ", v);
        } else
            bits(0x3E, 0x02, pick(word, v, "HIDDEN NORMAL") << 1);
    } else if (!strcmp(word, "SLOWREF"))
        bits(0x3D, 0x80, pick(word, v, "OFF ON") << 7);
    else if (!strcmp(word, "BUS")) {
        n = pick(word, v, "1 2 3 4 5") + 1;
        bits(0x3B, 0x20, n == 1 ? 0x20 : 0);
        if (n > 1)
            bits(0x3D, 0x03, n == 5 ? 0 : n - 1);
    } else if (!strcmp(word, "BUSWAIT"))
        bits(0x3D, 0x08, pick(word, v, "OFF ON") << 3);
    else if (!strcmp(word, "IODELAY"))
        bits(0x3D, 0x20, pick(word, v, "OFF ON") << 5);
    else if (!strcmp(word, "A20"))
        bits(0x3B, 0x02, pick(word, v, "ON KBC") << 1);
    else if (!strcmp(word, "SHADOW"))
        shadow(v);
    else if (!strcmp(word, "NOCACHE"))
        area(v, 0);
    else if (!strcmp(word, "RAMOFF"))
        area(v, 1);
    else if (!strcmp(word, "SAVE"))
        save_name = v;
    else if (!strcmp(word, "BIOSSAVE"))
        bios_save = v;
    else if (!strcmp(word, "BIOSLOAD"))
        bios_load = v;
    else if (!strcmp(word, "BIOSPOKE"))
        bios_poke = v;
    else if (!strcmp(word, "BOOT")) {
        pick(word, v, "WARM JUMP");
        bios_boot = v;
    } else if (!memcmp(word, "REG", 3)) {
        reg = (unsigned)hex(word + 3, 0x3F);
        if (reg < 0x30)
            fail("Registers are 30 to 3F, not ", word + 3);
        R(reg) = (unsigned char)hex(v, 0xFF);
        changed |= 1 << (reg - 0x30);
    } else
        fail("Unknown option. MXCTL /? lists them: ", word);
}

/* CHECKS: */

static void need_force(const char *why)
{
    if (!force)
        fail(why, " Add FORCE to do it anyway.");
    printf("FORCE: %s\n", why);
}

static void check(void)
{
    unsigned mhz, reg;
    int n, code, divider;
    unsigned long start, size;

    if (R(0x3B) & 0x10)
        fail("Register 3B bit 4 hangs the board.", "");
    if ((R(0x3E) & 0x60) == 0x60)
        fail("Register 3E bits 6 and 5 may not both be 1. The board hangs.", "");
    for (n = 0; n < 2; n++) {
        code = R(0x36) >> 4 * n & 15;
        if (!(code & 7))
            continue;
        size = 0x8000UL << (code & 7);
        start = ((unsigned long)R(0x34 + n) << 16) & ~(size - 1);
        if (start <= 0x10000UL && start + size > 0x10000UL)
            fail("An area may not hold 10000-17FFF. Reads there empty the cache.", "");
        if (code & 8 && (code != (now[6] >> 4 * n & 15) || R(0x34 + n) != now[4 + n]))
            need_force("RAM that is turned off may be in use.");
    }
    if (R(0x31) & ~now[1] & 0x80)
        need_force("A frozen cache loses what programs write to it.");
    if (R(0x37) & 15 && R(0x37) != now[7])
        need_force("Register 37 bits 3-0 can give wrong data.");
    if (R(0x3C) != now[12])
        need_force("Register 3C moves the RAM under DOS.");
    divider = R(0x3B) & 0x20 ? 1 : bus_divider[R(0x3D) & 3];
    if ((R(0x3B) ^ now[11]) & 0x20 || (R(0x3D) ^ now[13]) & 3) {
        mhz = cpu_mhz10();
        if (mhz / divider > BUS_LIMIT)
            need_force("The AT bus would run at over 17 MHz.");
    }
    if ((R(0x3A) ^ now[10]) & 0x3F || (R(0x3A) & 0x80) != (now[10] & 0x80))
        need_force("Shadow blocks move the top of extended RAM, and may hold drivers.");
    for (reg = 0x33; reg < 0x40; reg++)
        if (changed >> (reg - 0x30) & 1 && (reg == 0x33 || reg == 0x38 || reg == 0x39
                                            || reg == 0x3F))
            printf("Register %02X does not read back.\n", reg);
}

/* FILES: */

static void save_settings(void)
{
    static const unsigned char regs[] = { 0x30, 0x31, 0x34, 0x35, 0x36, 0x37, 0x3B, 0x3D,
                                          0x3E };
    FILE *f = fopen(save_name, "w");
    unsigned i;

    if (!f)
        fail("Cannot write ", save_name);
    for (i = 0; i < sizeof regs; i++)
        fprintf(f, "REG%02X=%02X\n", regs[i], mx_get(regs[i]));
    i = refresh_now();
    if (i >= REFRESH_LEAST && i <= REFRESH_NORMAL)
        fprintf(f, "REFRESH=%u\n", i);
    if (fclose(f))
        printf("MXCTL: The disk is full.\n");
    else
        printf("Saved to %s. MXCTL @%s sets them again.\n", save_name, save_name);
}

static void write_bios(void)
{
    int file;
    unsigned done, half;

    if (_dos_creatnew(bios_save, _A_NORMAL, &file))
        fail("Cannot make a new file ", bios_save);
    for (half = 0; half < 2; half++)
        if (_dos_write(file, MK_FP(0xF000, half << 15), 0x8000, &done) || done != 0x8000) {
            _dos_close(file);
            fail("The disk is full. Incomplete: ", bios_save);
        }
    _dos_close(file);
    printf("F0000-FFFFF is in %s.\n", bios_save);
}

static void read_bios(void)
{
    int file;
    unsigned done, half, segment = work_segment();
    char extra;

    if (_dos_open(bios_load, 0, &file))
        fail("Cannot open ", bios_load);
    for (half = 0; half < 2; half++)
        if (_dos_read(file, MK_FP(segment, half << 15), 0x8000, &done) || done != 0x8000)
            fail("A BIOS needs 65536 bytes: ", bios_load);
    if (_dos_read(file, &extra, 1, &done) || done)
        fail("A BIOS needs 65536 bytes: ", bios_load);
    _dos_close(file);
    if (*(unsigned char far *)MK_FP(segment, 0xFFF0) != 0xEA)
        need_force("The file has no jump at FFF0, so it is not a BIOS.");
}

/* E000,90,90 */
static unsigned parse_poke(unsigned *at)
{
    unsigned count = 0;
    unsigned char far *to = MK_FP(work_segment(), 0);
    char *part = strtok(bios_poke, ",");

    *at = (unsigned)hex(part ? part : "", 0xFFFF);
    while ((part = strtok(NULL, ",")) != NULL)
        to[count++] = (unsigned char)hex(part, 0xFF);
    if (!count || (unsigned long)*at + count > 0x10000UL)
        fail("BIOSPOKE needs an offset and bytes: E000,90,90", "");
    return count;
}

/* Our AMI BIOS has this text and keeps shadow RAM on a warm start. */
static int keeps_shadow(void)
{
    static const char text[] = "More MX83C305 setup options";
    const char far *bios = MK_FP(0xF000, 0);
    unsigned i;

    for (i = 0; i < 0xFF00; i++)
        if (bios[i] == 'M' && !_fmemcmp(bios + i, text, sizeof text - 1))
            return 1;
    return 0;
}

static void boot(void)
{
    union REGS r;
    int warm = !strcmp(bios_boot, "WARM");

    if (warm && !keeps_shadow())
        printf("This BIOS may go back to ROM. It is not the one with the warm start.\n");
    printf("Starting the BIOS in shadow RAM.\n");
    r.h.ah = 0x0D;                      /* Write all disk buffers */
    intdos(&r, &r);
    delay(3000);                        /* A disk cache may need the time */
    mx_reboot(warm);
}

/* MAIN: */

int main(int argc, char **argv)
{
    unsigned mask = 0, n, at = 0, count = 0;
    int i, bios;

    if (argc == 2 && (!strcmp(argv[1], "/?") || !strcmp(argv[1], "-?")))
        usage();
    if (!is_386() || !chipset_found())
        fail("No MX83C305 chipset here.", "");
    v86 = machine_status() & 1;
    for (n = 0; n < 16; n++)
        want[n] = now[n] = (unsigned char)mx_get(0x30 + n);
    want[3] = want[8] = want[9] = want[15] = 0;
    now[3] = now[8] = now[9] = now[15] = 0;

    for (i = 1; i < argc; i++)
        option(argv[i]);

    bios = bios_load || bios_poke;
    if (bios_load && bios_poke)
        fail("BIOSLOAD and BIOSPOKE do not go together.", "");
    if (bios && !(R(0x3A) & 0x80))
        fail("The BIOS runs from ROM. Add SHADOW=RO FORCE to copy it to shadow RAM.", "");
    check();
    for (n = 0; n < 16; n++)
        if (want[n] != now[n] || changed >> n & 1)
            mask |= 1 << n;
    /* In V86 mode a memory manager owns the memory map and the interrupt flag. */
    if (v86 && (mask & ~0x2001 || bios || bios_boot))
        fail("A memory manager such as EMM386 is active. Only BUS=2 to 5, BUSWAIT,\n"
             "IODELAY, SLOWREF, HITS and the refresh count work with it.", "");
    if (bios_load)
        read_bios();
    if (bios_poke)
        count = parse_poke(&at);

    if (bios_save)
        write_bios();
    if (mask & 0x0400) {
        if (mx_shadow(R(0x3A))) {
            printf("MXCTL: The copy in shadow RAM is bad. The old setting is back.\n");
            return 1;
        }
        mask &= ~0x0400;
    }
    if (v86) {
        if (mask & 1) {
            outp(0x22, 0x30);
            outp(0x23, R(0x30));
        }
        if (mask & 0x2000) {
            outp(0x22, 0x3D);
            outp(0x23, R(0x3D));
        }
    } else if (mask)
        mx_apply(want, mask);
    if (refresh_count) {
        outp(0x43, 0x54);
        outp(0x41, refresh_count);
    }
    if (bios) {
        if (mx_write(0xF000, at, work_segment(), count)) {
            printf("MXCTL: The BIOS in shadow RAM does not match. Turn the power off.\n");
            return 1;
        }
        printf("The BIOS in shadow RAM is changed.\n");
    }

    for (n = 0; n < 16; n++)
        now[n] = (unsigned char)mx_get(0x30 + n);
    if (save_name)
        save_settings();
    if (bios_boot)
        boot();
    if (show_bench)
        bench();
    else if (!bios_save && !save_name && !bios)
        show();
    return 0;
}
