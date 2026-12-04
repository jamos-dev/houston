; Houston - GDT loader

global gdt_load

; void gdt_load(struct gdt_ptr *ptr)
; Argument: [esp+4] = ptr
gdt_load:
    mov eax, [esp+4]
    lgdt [eax]
    ret
