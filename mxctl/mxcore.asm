; Register, cache and shadow RAM routines of MXCTL for the MX83C305. UASM syntax, 386.
; C calls them near, with cdecl arguments.

        .386
        include cache.inc

ENTER_CORE macro
        push bp
        mov bp, sp
        push bx
        push si
        push di
        push ds
        push es
        pushf
        cli
        cld
endm

LEAVE_CORE macro
        popf
        pop es
        pop ds
        pop di
        pop si
        pop bx
        pop bp
        ret
endm

_TEXT segment word public use16 'CODE'
        assume cs:_TEXT

        public _mx_get, _mx_apply, _mx_shadow, _mx_write, _mx_time, _mx_reboot

; unsigned mx_get(unsigned reg)
_mx_get proc near
        push bp
        mov bp, sp
        pushf
        cli
        mxin <byte ptr [bp+4]>
        popf
        xor ah, ah
        pop bp
        ret
_mx_get endp

; void mx_apply(unsigned char *values, unsigned mask)
; Sets registers 30h to 3Fh where the mask has a 1, with the cache off meanwhile.
_mx_apply proc near
        ENTER_CORE
        mov di, [bp+4]
        mov dx, [bp+6]
        mov es, [bp-8]                  ; The DS of the caller
        CACHE_STOP
        test dh, 40h
        jz apply_31
        mov bl, es:[di+0Eh]
apply_31:
        test dl, 2
        jz apply_rest
        mov bh, es:[di+1]
apply_rest:
        and dx, 1011111111111101b       ; 31h and 3Eh come last
        push bx
        mov cl, dl
        mxin 36h                        ; No areas while 34h and 35h change. With RAM off
        mov ch, al                      ; in 36h an area could cross this code
        mov ah, 0
        mov al, 36h
        mxout
        xor bx, bx
apply_next:
        shr dx, 1
        jnc apply_skip
        lea ax, [bx+30h]
        mov ah, es:[bx+di]
        mxout
apply_skip:
        inc bx
        cmp bx, 16
        jb apply_next
        test cl, 40h
        jnz apply_start
        mov ah, ch                      ; 36h is not in the mask
        mov al, 36h
        mxout
apply_start:
        pop bx
        CACHE_START
        LEAVE_CORE
_mx_apply endp

; int mx_shadow(unsigned value)
; Sets 3Ah. Blocks that were not read from shadow RAM before get a copy of the ROM first.
; Returns 0, or 1 if a copy is bad. Then 3Ah is as before.
_mx_shadow proc near
        ENTER_CORE
        sub sp, 6                       ; -14 old value, -16 sums, -18 blocks to copy
        CACHE_STOP
        push bx
        mxin 3Ah
        xor ah, ah
        mov [bp-14], ax
        mov word ptr [bp-16], 0
        mov dl, [bp+4]
        xor dh, dh
        test dl, 80h
        jz shadow_set                   ; All reads go to ROM
        mov dl, al
        and dl, 3Fh
        or dl, 0C0h                     ; Bits 7:6 stand for F0000h
        test al, 80h
        jnz shadow_old
        xor dl, dl
shadow_old:
        not dl
        mov al, [bp+4]
        and al, 3Fh
        or al, 0C0h
        and dl, al                      ; Blocks that are new
shadow_set:
        mov [bp-18], dx
        or dl, dl
        jz shadow_final
        mov ah, [bp+4]
        and ah, 3Fh
        or ah, 40h                      ; Read ROM, write RAM
        mov al, 3Ah
        mxout
        mov di, 1
        call shadow_blocks
shadow_final:
        mov ah, [bp+4]
        mov al, 3Ah
        mxout
        xor ax, ax
        cmp word ptr [bp-18], 0
        je shadow_done
        xor di, di
        call shadow_blocks              ; The sums must come to 0
        mov ax, [bp-16]
        or ax, ax
        jz shadow_done
        mov ah, [bp-14]
        mov al, 3Ah
        mxout
        mov ax, 1
shadow_done:
        mov [bp-14], ax
        pop bx
        CACHE_START
        mov ax, [bp-14]
        add sp, 6
        LEAVE_CORE

; DI = 1: copies each new block onto itself and adds it up. DI = 0: subtracts it.
shadow_blocks:
        mov dx, [bp-18]
        mov bx, 0C000h
block_next:
        shr dl, 1
        jnc block_skip
        mov ds, bx
        mov es, bx
        xor si, si
        mov cx, 4000h
block_word:
        lodsw                           ; Read once. An empty block gives other data each time
        or di, di
        jz block_check
        mov es:[si-2], ax
        rol ax, 1
        add ax, si
        add [bp-16], ax
        jmp block_count
block_check:
        rol ax, 1
        add ax, si
        sub [bp-16], ax
block_count:
        dec cx
        jnz block_word
block_skip:
        add bx, 800h
        or dl, dl
        jnz block_next
        retn
_mx_shadow endp

; int mx_write(unsigned to_seg, unsigned to, unsigned from_seg, unsigned bytes)
; Writes to shadow RAM that is on, from offset 0 of from_seg. 0 bytes are 64 KB. The write
; protection is as before afterwards. Returns 0, or 1 if the data does not read back.
_mx_write proc near
        ENTER_CORE
        sub sp, 2                       ; -14 result
        CACHE_STOP
        push bx
        mxin 3Ah
        mov bl, al
        mov ah, al
        or ah, 0C0h
        mov al, 3Ah
        mxout
        mov dx, 1                       ; Two rounds: copy, compare
write_round:
        mov ds, [bp+8]
        mov es, [bp+4]
        xor si, si
        mov di, [bp+6]
        mov cx, [bp+10]
        mov ax, cx
        dec cx                          ; 0 is 64 KB
        or dx, dx
        jz write_compare
        rep movsb
        movsb
        dec dx
        jmp write_round
write_compare:
        xor ax, ax
        repe cmpsb
        jne write_bad
        cmpsb
        je write_good
write_bad:
        inc ax
write_good:
        mov [bp-14], ax
        mov ah, bl
        mov al, 3Ah
        mxout
        pop bx
        CACHE_START
        mov ax, [bp-14]
        add sp, 2
        LEAVE_CORE
_mx_write endp

; unsigned mx_time(unsigned kind, unsigned count, unsigned segment, unsigned passes)
; Ticks of 1/1193182 s, up to 55 ms. Kinds: 0 word reads, 1 word writes of what is there,
; 2 DIV by a word, 3 DIV by a dword, 4 writes to port 80h, 5 a loop of mixed code.
_mx_time proc near
        ENTER_CORE
        in al, 61h
        mov ah, al
        push ax
        and al, 0FCh
        out 61h, al
        mov al, 0B0h
        out 43h, al
        jmp $+2
        mov al, 0FFh
        out 42h, al
        jmp $+2
        out 42h, al
        mov ds, [bp+8]
        mov es, [bp+8]
        mov di, [bp+10]
        mov bx, [bp+4]
        shl bx, 1
        mov bx, cs:time_table[bx]
        in al, 61h
        and al, 0FCh
        or al, 1
        out 61h, al
time_pass:
        mov cx, [bp+6]
        xor si, si
        call bx
        dec di
        jnz time_pass
        in al, 61h
        and al, 0FCh
        out 61h, al
        in al, 42h
        mov dl, al
        in al, 42h
        mov dh, al
        not dx
        pop ax
        mov al, ah
        out 61h, al
        mov ax, dx
        LEAVE_CORE

time_table dw time_read, time_write, time_div16, time_div32, time_port, time_code
time_read:
        rep lodsw
        retn
time_write:                             ; The stack and the program are not in this block
        push di
        xor di, di
        xor ax, ax
        rep stosw
        pop di
        retn
time_div16:
        push bx
        mov bx, 1
div16_next:
        xor dx, dx
        rept 16
        div bx
        endm
        dec cx
        jnz div16_next
        pop bx
        retn
time_div32:
        push ebx
        mov ebx, 1
        xor eax, eax
div32_next:
        xor edx, edx
        rept 16
        div ebx
        endm
        dec cx
        jnz div32_next
        pop ebx
        retn
time_port:
        in al, 80h
time_port_next:
        out 80h, al
        dec cx
        jnz time_port_next
        retn
time_code:                              ; Jumps, calls, shifts and 2 KB of data
        push bx
        xor bx, bx
code_next:
        mov ax, [si]
        add bx, ax
        shl ax, 3
        xor bx, ax
        call code_call
        add si, 6
        and si, 7FEh
        test al, 1
        jz code_even
        inc bx
code_even:
        dec cx
        jnz code_next
        pop bx
        retn
code_call:
        add ax, [si+2]
        ror ax, 1
        retn
_mx_time endp

; void mx_reboot(unsigned how)
; 1 = reset of the CPU, which keeps the registers and the shadow RAM. 0 = jump to FFFF:0.
; Reads of F0000h stay as they are. The write protection goes on.
_mx_reboot proc near
        mov bp, sp
        mov dx, [bp+2]
        cli
        cld
        xor ax, ax
        mov ds, ax
        mov word ptr ds:[472h], 1234h
        CACHE_STOP
        mxin 3Ah
        and al, 0BFh
        mov ah, al
        mov al, 3Ah
        mxout
        or dx, dx
        jz reboot_jump
        mov al, 0Fh + 80h               ; Shutdown code 0, a full start
        out 70h, al
        jmp $+2
        xor al, al
        out 71h, al
reboot_wait:
        in al, 64h
        test al, 2
        jnz reboot_wait
        mov al, 0FEh
        out 64h, al
reboot_halt:
        hlt
        jmp reboot_halt
reboot_jump:
        db 0EAh
        dw 0, 0FFFFh
_mx_reboot endp

_TEXT ends
        end
