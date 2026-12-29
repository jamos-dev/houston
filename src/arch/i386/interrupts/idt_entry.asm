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
global interrupt_dispatch
global idt_load

extern idt_handler

; INT pushes no error code. Pass the saved user registers to C via cdecl.
VECTOR_SYSCALL equ 0x80
global idt_stub_syscall
extern syscall_dispatch
idt_stub_syscall:
    push 0
    push VECTOR_SYSCALL
    pushad
    mov eax, syscall_dispatch
    jmp interrupt_dispatch

; Exceptions without error code from CPU
idt_stub_de:
    push 0
    push VECTOR_DIVIDE_ERROR
    jmp idt_stub_common

idt_stub_ud:
    push 0
    push VECTOR_INVALID_OPCODE
    jmp idt_stub_common

; Exceptions with error code from CPU
idt_stub_gp:
    push VECTOR_GENERAL_PROTECT
    jmp idt_stub_common

idt_stub_pf:
    push VECTOR_PAGE_FAULT
    jmp idt_stub_common

idt_stub_common:
    pushad
    mov eax, idt_handler

; Shared with pic_stub_common. EAX = cdecl handler, ESP = PUSHAD frame.
; EBX survives C and context switches. Keep segment slots outside the C frame.
interrupt_dispatch:
    mov ebx, esp
    push ds
    push es
    push fs
    push gs

    ; Ring 0 SS is the flat kernel data selector, including on TSS entry.
    mov dx, ss
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    cld

    and esp, -16
    sub esp, 12
    push ebx
    call eax

    lea esp, [ebx - 4 * 4]  ; Four 32-bit segment slots below the frame.
    pop gs
    pop fs
    pop es
    pop ds
    popad
    add esp, 8              ; Skip vector and error code.
    iretd                   ; Also restores ESP and SS on return to Ring 3.

; void idt_load(struct idt_ptr *ptr)
idt_load:
    mov eax, [esp+4]
    lidt [eax]
    ret
