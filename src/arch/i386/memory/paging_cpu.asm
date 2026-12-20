; Houston - i386 paging control registers

section .text
global paging_enable
global paging_read_cr2
global paging_flush_tlb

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

; cdecl: no arguments. EAX returns the linear address of the last page fault.
paging_read_cr2:
    mov eax, cr2
    ret

; cdecl: no arguments or result. Reload CR3 on i386, clobbering only EAX.
paging_flush_tlb:
    mov eax, cr3
    mov cr3, eax
    ret
