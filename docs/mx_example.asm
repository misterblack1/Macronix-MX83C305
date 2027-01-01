; MX83C305 examples: reset value capture, DRAM sizing, shadow RAM, cache
; UASM or JWasm syntax, 8086 instructions
; Assemble with -bin

iodelay macro
        jmp $+2
        jmp $+2
endm

; Writes AH to register AL. No stack, no RAM. Destroys AL.
mxout macro
        out 22h, al
        iodelay
        mov al, ah
        out 23h, al
        iodelay
endm

; Loads and writes one register. Destroys AX.
mxset macro reg, value
        mov ax, value * 256 + reg
        mxout
endm

_TEXT segment word public 'CODE'
        assume cs:_TEXT
        org 100h

        jmp near ptr reset_dump
        jmp near ptr dram_size
        jmp near ptr shadow_bios
        jmp near ptr cache_on
        jmp near ptr cache_off
        jmp near ptr warm_start

; Copies registers 30h to 3Fh to CMOS 60h to 6Fh. No stack, no RAM.
; Run it before the first write to the chipset. Does nothing after a warm start,
; when the system flag of the keyboard controller is set.
; Destroys AX and BL. Returns to BP.
reset_dump:
        in al, 64h
        test al, 4
        jnz dump_done
        mov bl, 30h
dump_next:
        mov al, bl
        out 22h, al
        iodelay
        in al, 23h
        iodelay
        mov ah, al
        mov al, bl
        add al, 30h + 80h       ; NMI stays off
        out 70h, al
        iodelay
        mov al, ah
        out 71h, al
        iodelay
        inc bl
        cmp bl, 40h
        jb dump_next
dump_done:
        jmp bp

; Finds the type of each bank and sets 3Ch, 34h and 36h. No stack, no RAM.
; Needs refresh running, cache and shadow off, 34h and 36h = 0, DS = 0.
; Returns to BP with BL = 3Ch, 0 for no RAM.
dram_size:
        xor bl, bl
        xor cl, cl              ; Shift of this bank
size_bank:
        mov ah, 3               ; This bank alone, largest type
        shl ah, cl
        mov al, 3Ch
        mxout
        xor ch, ch              ; Type found so far
        xor di, di
size_probe:
        mov word ptr [di], 55AAh
        mov word ptr [di+4], 0AA55h
        xor word ptr ds:[0], 55AAh
        jnz size_probed
        xor word ptr ds:[4], 0AA55h
size_probed:
        jnz size_differ
        or ch, ch
        jnz size_typed          ; Alias seen, CH is the type
        inc ch
        mov di, 1800h
        jmp size_probe
size_differ:
        or ch, ch
        jz size_typed           ; Bank is empty
        inc ch
        mov di, 1000h
        cmp ch, 3
        jb size_probe
size_typed:
        mov al, ch
        shl al, cl
        or bl, al
        add cl, 2
        cmp cl, 8
        jb size_bank

        mov ah, bl
        mov al, 3Ch
        mxout
        mov al, bl
        and al, 0Fh
        cmp al, 0Fh             ; Banks 0 and 1 both type 3
        jne size_done
        mxset 34h, 0FFh
        mxset 36h, 09h
size_done:
        jmp bp

; Moves F0000h to FFFFFh into shadow RAM. Needs a stack in RAM, interrupts
; and cache off. Uses 64 KB at 3000:0000.
; Returns CF = 1 and runs from ROM if the copy is bad.
; Destroys AX, BX, CX, SI and DI.
shadow_bios:
        push ds
        push es
        cld
        mov ax, 0F000h
        mov ds, ax
        mov ax, 3000h
        mov es, ax
        call copy_64k
        push es                 ; Go on in the copy
        mov ax, offset in_copy
        push ax
        retf
in_copy:
        mxset 3Ah, 0C0h         ; Shadow on, writes on
        mov ax, 3000h
        mov ds, ax
        mov ax, 0F000h
        mov es, ax
        call copy_64k
        mxset 3Ah, 80h          ; Writes off
        xor si, si
        xor di, di
        mov cx, 8000h
        repe cmpsw
        mov bl, 80h
        je shadow_good
        mxset 3Ah, 0            ; Back to ROM
        mov bl, 0
shadow_good:
        push es
        mov ax, offset in_f000
        push ax
        retf
in_f000:
        cmp bl, 80h             ; CF = 1 if bad
        pop es
        pop ds
        ret

copy_64k:
        xor si, si
        xor di, di
        mov cx, 8000h
        rep movsw
        ret

; Sets 3Eh to AL with the cache on, then reads 32 KB to replace old lines.
; The CPU can crash at the switch when this code can be cached. So area 2 keeps its
; 64 KB out of the cache until the read is over. Area 1 stays as it is.
; The cache has to be off, area 2 not in use, and interrupts off. This routine must
; not cross a 64 KB boundary or be at 10000h to 1FFFFh, where it reads.
; Destroys AX, CX, DX and SI.
cache_on:
        push ds
        or al, 10h
        mov dl, al
        mov ax, offset cache_on
        mov cl, 4
        shr ax, cl
        mov cx, cs
        add ax, cx
        mov cl, 4
        shr ah, cl              ; The 64 KB block of this code
        mov al, 35h
        mxout
        mov al, 36h
        out 22h, al
        iodelay
        in al, 23h
        iodelay
        mov dh, al
        mov ah, al
        or ah, 10h              ; 64 KB, not cached
        mov al, 36h
        mxout
        mov ah, dl
        mov al, 3Eh
        mxout                   ; On. No write to RAM before the read is over
        mov ax, 1000h
        mov ds, ax
        xor si, si
        mov cx, 4000h
        cld
        rep lodsw
        mov ah, dh
        mov al, 36h
        mxout
        mxset 35h, 0
        pop ds
        ret

; Sets 3Eh to AL with the cache off. The cache is write-back, so the 32 KB read
; comes first and sends changed data to RAM. Needs interrupts off.
; No write may come between the read and the switch, not even to the stack.
; Destroys AX, CX, DL and SI.
cache_off:
        push ds
        and al, 0EFh
        mov dl, al
        mxset 31h, 0            ; A frozen cache takes no new lines
        mov ax, 1000h
        mov ds, ax
        xor si, si
        mov cx, 4000h
        cld
        rep lodsw
        mov ah, dl
        mov al, 3Eh
        mxout
        pop ds
        ret

; Lets a BIOS that was changed in shadow RAM start again. Run it first at every
; reset. CF = 1 if shadow RAM is on, after a reset of the CPU alone. The cache is
; then off and shadow RAM is protected. POST must skip its checksum, dram_size
; and shadow_bios, and must not write 3Ah and 3Ch.
; CF = 0 after the reset line or power on, and nothing is changed.
; No stack, no RAM. Destroys AX, BX, CX, DX, SI and DS. Returns to BP.
warm_start:
        cli
        mov al, 3Ah
        out 22h, al
        iodelay
        in al, 23h
        iodelay
        test al, 80h            ; Also clears CF
        jz cold_start
        and al, 0BFh            ; Writes off
        mov dh, al
        mov al, 3Eh
        out 22h, al
        iodelay
        in al, 23h
        iodelay
        and al, 0EFh            ; Cache off
        mov dl, al
        mxset 31h, 0
        mov ax, 1000h
        mov ds, ax
        xor si, si
        mov cx, 4000h
        cld
        rep lodsw
        mov ah, dl
        mov al, 3Eh
        mxout
        mov ah, dh
        mov al, 3Ah
        mxout
        stc
cold_start:
        jmp bp

_TEXT ends
        end
