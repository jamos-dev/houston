; Houston - GDT loader

global gdt_load

; void gdt_load(struct gdt_ptr *ptr)
; Argument: [esp+4] = ptr
gdt_load:
    mov eax, [esp+4]
    lgdt [eax]

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    jmp 0x08:.gdt_flush

.gdt_flush:
    ret
