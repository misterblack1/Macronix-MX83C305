; Register and cache macros for the MX83C305. UASM syntax, 386.
;
; The cache is write-back. Changed data reaches RAM only when other lines push it out, so
; 32 KB are read before the cache goes off, and nothing may write to RAM in between, not
; even a PUSH or a CALL.

mxout macro                             ; AL = register, AH = value. Destroys AL
        out 22h, al
        jmp $+2
        jmp $+2
        mov al, ah
        out 23h, al
        jmp $+2
        jmp $+2
endm

mxin macro reg                          ; Value to AL
        mov al, reg
        out 22h, al
        jmp $+2
        jmp $+2
        in al, 23h
        jmp $+2
        jmp $+2
endm

; Reads 32 KB from the segment in AX. Destroys AX, CX, SI and DS.
FLUSH   macro
        mov ds, ax
        xor si, si
        mov cx, 4000h
        rep lodsw
endm

; Cache off. BL = 3Eh and BH = 31h as they were. Needs interrupts off and DF = 0.
; Destroys AX, ECX, SI and DS.
CACHE_STOP macro
        mxin 3Eh
        mov bl, al
        mxin 31h
        mov bh, al
        and al, 7Fh                     ; A frozen cache takes no new lines
        mov ah, al
        mov al, 31h
        mxout
        mxin 36h                        ; The read does not fill the cache in an area that is
        mov cl, al                      ; not cached, so no areas meanwhile
        shl ecx, 16
        mov ah, 0
        mov al, 36h
        mxout
        mov ax, 1000h
        FLUSH
        mov ah, bl
        and ah, 0EFh
        mov al, 3Eh
        mxout
        shr ecx, 16
        mov ah, cl
        mov al, 36h
        mxout
endm

; Sets 3Eh to BL and 31h to BH. The cache has to be off. Destroys AX, CX, SI and DS.
; The CPU can crash when the cache goes on while the code of the switch can be cached, at
; some code addresses only. So both RAM areas of the chip keep the two 64 KB blocks around
; this code out of the cache until the old lines are replaced.
CACHE_START macro
        local no_cache, here, high_code, read_lines
        mov ah, bl
        and ah, 0EFh                    ; The timing first
        mov al, 3Eh
        mxout
        test bl, 10h
        jz no_cache
        mxin 34h
        push ax
        mxin 35h
        push ax
        mxin 36h
        push ax
        mov ah, 0
        mov al, 36h
        mxout
here:
        mov ax, offset here
        shr ax, 4
        mov cx, cs
        add ax, cx
        shr ax, 12                      ; The 64 KB block of this code
        mov cx, ax
        mov ah, cl
        mov al, 34h
        mxout
        mov ah, cl                      ; The code can go on in the next block
        inc ah
        mov al, 35h
        mxout
        mov ah, 11h                     ; 64 KB each, not cached
        mov al, 36h
        mxout
        mov ah, bl
        mov al, 3Eh
        mxout                           ; On. No write to RAM from here to the end of the read
        mov ax, 1000h
        cmp cl, 3
        jae read_lines
        mov ax, 5000h                   ; Not from the blocks of the code
read_lines:
        FLUSH
        mov ah, 0
        mov al, 36h
        mxout
        pop cx
        pop ax
        mov ah, al
        mov al, 35h
        mxout
        pop ax
        mov ah, al
        mov al, 34h
        mxout
        mov ah, cl
        mov al, 36h
        mxout
no_cache:
        mov ah, bh
        mov al, 31h
        mxout
endm
