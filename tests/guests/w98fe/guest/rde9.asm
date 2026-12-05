; RDE9.COM TEXT | RDE9.COM -f FILE - TEXT, or the bytes of FILE, to QEMU's
; debug console (port 0E9h), for a guest whose COM1 reports a write fault
; (the first edition after a restart: design record 0226, section 6). A
; DOS .COM, no C run time. Built by build-rde9.cmd with NASM.
        org 100h
start:  mov si, 81h
sk:     cmp byte [si], ' '
        jne chk
        inc si
        jmp sk
chk:    cmp byte [si], '-'
        jne text
        cmp byte [si+1], 'f'
        jne text
        add si, 3
        mov di, fname
cp:     mov al, [si]
        cmp al, 0Dh
        je cpd
        mov [di], al
        inc si
        inc di
        jmp cp
cpd:    mov byte [di], 0
        mov dx, fname
        mov ax, 3D00h
        int 21h
        jc done
        mov bx, ax
rd:     mov ah, 3Fh
        mov cx, 256
        mov dx, buf
        int 21h
        jc closef
        or ax, ax
        jz closef
        mov cx, ax
        mov si, buf
ob:     lodsb
        out 0E9h, al
        loop ob
        jmp rd
closef:     mov ah, 3Eh
        int 21h
        jmp done
text:   mov al, [si]
        cmp al, 0Dh
        je eol
        out 0E9h, al
        inc si
        jmp text
eol:    mov al, 0Dh
        out 0E9h, al
        mov al, 0Ah
        out 0E9h, al
done:   mov ax, 4C00h
        int 21h
fname:  times 80 db 0
buf:    times 256 db 0
