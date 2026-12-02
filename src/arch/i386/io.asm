; Houston - I/O port access functions

global inb
global outb

; unsigned char inb(unsigned short port)
; Argument: [esp+4] = port
inb:
    movzx eax, word [esp+4]   ; eax = port
    mov dx, ax
    in  al, dx
    ret

; void outb(unsigned short port, unsigned char val)
; Arguments: [esp+4] = port, [esp+6] = val
outb:
    movzx eax, word [esp+4]   ; eax = port
    mov dx, ax
    mov al, byte [esp+6]      ; al = val
    out dx, al
    ret
