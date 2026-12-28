; void tss_load(uint16_t selector)
; i386 cdecl: [esp + 4] holds the selector. No return value or GPR clobbers.
; CPL 0 only. LTR marks the available TSS descriptor busy in the writable GDT.

global tss_load

tss_load:
    ltr word [esp + 4]
    ret
