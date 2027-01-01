; Code added to the AMI BIOS of the MX83C305 board by build_ami386.py.
;
; It goes into the unused bytes at F000:CF40. The entry points are the first
; jumps, so their addresses stay.

        bits    16
        cpu     386
        org     0CF40h

; Routines and data in the AMI BIOS:
OPTION          equ     8300h   ; AL = option number, returns AL, ZF set if 0
CHIP_IN         equ     8BC7h   ; AL = register, returns AL
CHIP_OUT        equ     8BD4h   ; AL = register, AH = value
CMOS_IN         equ     0EE94h  ; AL = address, returns AL
SCREEN_START    equ     4A9Fh   ; Sets the video mode of the setup
COLOR_SET       equ     0E037h  ; Number of the color set in the low 4 bits
ATTRIBUTES      equ     0E1A2h  ; Four pairs, normal and under the selection bar

BRIGHT          equ     4A1Eh   ; Bits that make text bright
BLUE_SET        equ     3       ; The color set with a white selection bar

; Setup options that the builder puts in unused records:
OPT_PROTECT     equ     3       ; Shadow RAM write protection
OPT_FAST_BUS    equ     12      ; AT bus at SCLK/1
OPT_SLOW_REF    equ     18      ; 120 us refresh
OPT_DRAM_WAIT   equ     19      ; Extra DRAM wait state
OPT_BUS_WAIT    equ     29      ; Extra AT bus wait states

; Places in POST that the code goes back to:
POST_COLD       equ     1D0Ah   ; Writes the init table, starts refresh
POST_REFRESH    equ     1D31h   ; Starts refresh
POST_SIZE       equ     1D66h   ; Sizes the DRAM banks, AX = 033Ch
POST_SIZED      equ     1E88h   ; The bank types are set
POST_SUM_OK     equ     0CC33h  ; The checksum of the BIOS is right
POST_BEEP       equ     0F4A5h  ; Beeps BP times and stops
FINAL_SETUP     equ     1C4Ah   ; Sets wait states, cache mode, A20 and speed
SHADOW_OPEN     equ     1BA4h   ; Sets 3Ah bit 6
SHADOW_CLOSE    equ     1BB2h   ; Sets 3Ah bit 6 as the option says

INDEX           equ     22h
DATA            equ     23h
CACHE_ON        equ     10h     ; 3Eh
SHADOW_ON       equ     80h     ; 3Ah
FAST_BUS        equ     20h     ; 3Bh

%macro IODELAY 0
        jmp     short $+2
        jmp     short $+2
%endmacro

; Reads register %1 into AL. No stack and no RAM.
%macro MXGET 1
        mov     al, %1
        out     INDEX, al
        IODELAY
        in      al, DATA
        IODELAY
%endmacro

; Writes AH to register %1. No stack and no RAM. Destroys AL.
%macro MXPUT 1
        mov     al, %1
        out     INDEX, al
        IODELAY
        mov     al, ah
        out     DATA, al
        IODELAY
%endmacro

        jmp     strict near timing
        jmp     strict near protect
        jmp     strict near screen
        jmp     strict near colors
        jmp     strict near bright_al
        jmp     strict near bright_bl
        jmp     strict near cache_off
        jmp     strict near keep_shadow
        jmp     strict near checksum
        jmp     strict near init
        jmp     strict near sizing
        jmp     strict near final
        jmp     strict near open
        jmp     strict near close

; WARM START:
; A reset of the CPU alone keeps the chipset registers and the RAM. Bit 7 of 3Ah
; is then still set, and the code that runs here comes from shadow RAM. POST goes
; on from there, so a changed BIOS in shadow RAM is the one that starts. The reset
; line and power on clear the bit, and then POST starts from the ROM.

; Replaces the jump that writes 0 to 3Ah. Keeps bit 7, and shadow RAM becomes read
; only. Returns through the word in the ROM at SS:SP, as the original does.
keep_shadow:
        MXGET   3Ah
        and     al, SHADOW_ON
        mov     ah, al
        MXPUT   3Ah
        ret

; Comes here when the checksum is wrong. A changed BIOS in shadow RAM may have any
; checksum.
checksum:
        MXGET   3Ah
        test    al, SHADOW_ON
        jnz     .go_on
        mov     bp, 9
        jmp     POST_BEEP
.go_on:
        jmp     POST_SUM_OK

; Replaces the jump to the init table. The table turns shadow RAM off and empties
; the bank types, which takes the RAM away from under the code.
init:
        MXGET   3Ah
        test    al, SHADOW_ON
        jz      .cold
        mov     si, .values
.next:
        cs lodsw                        ; AL = register, AH = value
        out     INDEX, al
        IODELAY
        mov     al, ah
        out     DATA, al
        IODELAY
        cmp     si, .end
        jb      .next
        jmp     POST_REFRESH
.cold:
        jmp     POST_COLD

; The values of the init table, and 0 for the registers that only a program sets.
; 3Ah and 3Ch stay. 36h comes before 34h and 35h, or an area with its RAM off could
; move over this code.
.values:
        db      3Eh, 06h
        db      30h, 00h
        db      31h, 00h
        db      32h, 00h
        db      36h, 00h
        db      34h, 00h
        db      35h, 00h
        db      37h, 00h
        db      3Bh, 01h
        db      3Dh, 43h
.end:

; Replaces the start of the sizing of the banks, which sets each one to other types.
sizing:
        MXGET   3Ah
        test    al, SHADOW_ON
        jnz     .known
        mov     ax, 033Ch
        jmp     POST_SIZE
.known:
        jmp     POST_SIZED

; CACHE:
; The cache is write-back, so its changed lines have to go to RAM before it is
; turned off. A read of 32 KB pushes them out. No write may come after it, not even
; to the stack.

; Replaces the routine at 8BA5h, which only clears the bit. No RAM, but the return
; address can be in the ROM. Destroys AX, CX, SI and DS.
cache_off:
        MXGET   3Eh
        test    al, CACHE_ON
        jz      .done
        mov     ah, 0                   ; A frozen cache takes no new lines
        MXPUT   31h
        mov     ax, 1000h
        mov     ds, ax
        xor     si, si
        mov     cx, 4000h
        cld
        rep     lodsw
        MXGET   3Eh
        and     al, ~CACHE_ON & 0FFh
        mov     ah, al
        MXPUT   3Eh
.done:
        ret

; Calls BP with the cache off, then turns it on again if it was on. Interrupts have
; to be off. Keeps all registers but the flags.
with_cache_off:
        push    ax
        push    cx
        push    si
        push    ds
        MXGET   3Eh
        push    ax
        call    cache_off
        pop     ax
        pop     ds
        pop     si
        pop     cx
        test    al, CACHE_ON
        pop     ax
        jnz     .was_on
        call    bp
        ret
.was_on:
        call    bp
        push    ax
        push    cx
        push    si
        push    ds
        mov     ah, 0Fh                 ; Area 2 keeps this code out of the cache during
        MXPUT   35h                     ; the switch. Code in shadow RAM can crash without
        MXGET   36h                     ; that
        push    ax                      ; Area 1 stays. A board with 16 MB uses it
        or      al, 10h
        mov     ah, al
        MXPUT   36h
        MXGET   3Eh
        or      al, CACHE_ON
        mov     ah, al
        MXPUT   3Eh
        mov     ax, 1000h               ; Replace old lines. No write to RAM before that
        mov     ds, ax
        xor     si, si
        mov     cx, 4000h
        cld
        rep     lodsw
        pop     ax
        mov     ah, al
        MXPUT   36h
        mov     ah, 0
        MXPUT   35h
        pop     ds
        pop     si
        pop     cx
        pop     ax
        ret

; Replace three calls that change 3Eh or 3Ah late in POST, when the cache is on.
final:
        push    bp
        mov     bp, FINAL_SETUP
        jmp     short with_bp
open:
        push    bp
        mov     bp, SHADOW_OPEN
        jmp     short with_bp
close:
        push    bp
        mov     bp, SHADOW_CLOSE
with_bp:
        call    with_cache_off
        pop     bp
        ret

; Replaces a CMOS read, after the bus clock is set and all shadow RAM is
; filled. Sets the bits of registers 3Dh and 3Bh that the AMI BIOS leaves alone.
timing:
        push    ax
        push    bx
        push    cx
        push    dx
        xor     dl, dl
        mov     al, OPT_SLOW_REF
        call    OPTION
        jz      .refresh_set
        or      dl, 80h
.refresh_set:
        mov     al, OPT_DRAM_WAIT
        call    OPTION
        jz      .dram_set
        or      dl, 40h
.dram_set:
        mov     al, OPT_BUS_WAIT
        call    OPTION
        jz      .bus_set
        or      dl, 0Ch
.bus_set:
        mov     al, 3Dh
        call    CHIP_IN
        and     al, 33h
        or      al, dl
        mov     ah, al
        mov     al, 3Dh
        call    CHIP_OUT

        ; SCLK/1 goes over the bus clock in 3Dh.
        xor     dl, dl
        mov     al, OPT_FAST_BUS
        call    OPTION
        jz      .clock_set
        mov     dl, FAST_BUS
.clock_set:
        mov     al, 3Bh
        call    CHIP_IN
        and     al, ~FAST_BUS & 0FFh
        or      al, dl
        mov     ah, al
        mov     al, 3Bh
        call    CHIP_OUT

        ; With only the system BIOS in shadow RAM the AMI BIOS leaves it open
        ; for writes. Set it as the option says.
        mov     al, 3Ah
        call    CHIP_IN
        call    protect
        mov     al, 3Ah
        call    CHIP_OUT
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        jmp     CMOS_IN

; Replaces the call that sets the video mode when the setup starts. With blinking
; off, bit 7 of an attribute makes the background bright.
screen:
        call    SCREEN_START
        push    ax
        push    bx
        mov     ax, 1003h
        xor     bx, bx
        int     10h
        pop     bx
        pop     ax
        ret

; Replaces the end of the routine that loads a color set. That routine makes the
; colors of the selection bar by exchanging text and background, so the bar is
; gray. This makes it white in one set.
colors:
        pop     di
        pop     si
        mov     al, [COLOR_SET]
        and     al, 0Fh
        cmp     al, BLUE_SET
        jne     .done
        or      byte [ATTRIBUTES + 1], 80h
        or      byte [ATTRIBUTES + 3], 80h
        or      byte [ATTRIBUTES + 5], 80h
.done:
        ret

; Replace OR AL,[BRIGHT] and OR BL,[BRIGHT]. Bright text on the white bar would be
; white on white, so it stays blue there.
bright_al:
        test    al, al
        js      .done
        or      al, [BRIGHT]
.done:
        ret

bright_bl:
        test    bl, bl
        js      .done
        or      bl, [BRIGHT]
.done:
        ret

; Replaces AND AL,BFh and XCHG AL,AH where the AMI BIOS protects shadow RAM.
; AL = value of register 3Ah, returned in AH. AH is returned in AL.
protect:
        push    bx
        push    cx
        push    dx
        push    ax
        mov     al, OPT_PROTECT
        call    OPTION
        pop     ax
        pop     dx
        pop     cx
        pop     bx
        jz      .open
        and     al, 0BFh
        jmp     short .done
.open:
        or      al, 40h
.done:
        xchg    al, ah
        ret
