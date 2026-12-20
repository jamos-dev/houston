; Houston - I/O port access functions

global inb
global outb
global io_wait

; unsigned char inb(unsigned short port)
; Argument: [esp+4] = port
inb:
    movzx eax, word [esp+4]   ; eax = port
    mov dx, ax
    in  al, dx
    ret

; void outb(unsigned short port, unsigned char val)
; Arguments: [esp+4] = port, [esp+8] = val
outb:
    movzx eax, word [esp+4]   ; eax = port
    mov dx, ax
    mov al, byte [esp+8]      ; al = val
    out dx, al
    ret

; void io_wait(void)
; Delay via port 0x80 (no-op on QEMU, acts as timing barrier)
io_wait:
    mov dx, 0x80
    mov al, 0x00
    out dx, al
    ret
