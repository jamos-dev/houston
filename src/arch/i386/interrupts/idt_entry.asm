; Houston - IDT interrupt gate stubs for i386 kernel

; Exception vectors:
;   DE  - Divide Error (0) — no error code
;   UD  - Invalid Opcode (6) — no error code
;   GP  - General Protection Fault (13) — error code from CPU
;   PF  - Page Fault (14) — error code from CPU

VECTOR_DIVIDE_ERROR       equ 0
VECTOR_INVALID_OPCODE     equ 6
VECTOR_GENERAL_PROTECT    equ 13
VECTOR_PAGE_FAULT         equ 14

global idt_stub_de
global idt_stub_ud
global idt_stub_gp
global idt_stub_pf
global idt_stub_common
global idt_load

extern idt_handler

; Exceptions without error code from CPU
idt_stub_de:
    push 0                  ; error code placeholder
    push VECTOR_DIVIDE_ERROR
    jmp idt_stub_common

idt_stub_ud:
    push 0                  ; error code placeholder
    push VECTOR_INVALID_OPCODE
    jmp idt_stub_common

; Exceptions with error code from CPU
idt_stub_gp:
    push VECTOR_GENERAL_PROTECT
    jmp idt_stub_common

idt_stub_pf:
    push VECTOR_PAGE_FAULT
    jmp idt_stub_common

; Common stub — save registers, call C handler, restore, iret
idt_stub_common:
    call get_eip
get_eip:
    pop eax                 ; save EIP
    push eax

    push edi
    push esi
    push ebp
    push ebx
    push edx
    push ecx
    push eax                ; EIP

    push ss
    pushfd

    ; Stack: [ESP+0]=EFLAGS, [ESP+4]=SS, [ESP+8]=EIP, ..., [ESP+40]=vector
    mov eax, [esp+40]       ; vector
    mov edx, esp            ; interrupt_frame
    push eax                ; vector argument
    push edx                ; frame argument
    call idt_handler
    add esp, 8              ; clean up arguments

    popfd                   ; restore registers
    pop ss
    pop eax
    pop ecx
    pop edx
    pop ebx
    pop ebp
    pop esi
    pop edi

    add esp, 8              ; skip vector + placeholder/error code
    iret

; void idt_load(struct idt_ptr *ptr)
idt_load:
    mov eax, [esp+4]
    lidt [eax]
    ret
