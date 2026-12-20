; Houston - Enable classic 32-bit paging

section .text
global paging_enable

; cdecl: [esp + 4] = aligned physical page directory address, no return value.
; Requires protected mode and identity-mapped code and stack.
; Clobbers EAX and arithmetic flags. Preserves IF and callee-saved registers.
paging_enable:
    mov eax, [esp + 4]
    mov cr3, eax

    mov eax, cr0
    or eax, 1 << 31       ; CR0.PG
    mov cr0, eax
    ret
