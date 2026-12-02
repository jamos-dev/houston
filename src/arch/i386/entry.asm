; Houston - Entry point for i386 kernel
; Multiboot 1 compliant

extern kernel_main

section .multiboot_header
align 4
    dd 0x1badb002        ; Multiboot magic
    dd 0x00000003        ; Multiboot flags (video + memory info)
    dd -(0x1badb002 + 0x00000003)  ; Checksum

section .text.global.entry
global entry
extern _boot_stack_pointer
extern kernel_main

entry:
    ; Multiboot guarantees:
    ; - 4-byte aligned EBX = mbi pointer
    ; - ESP is not guaranteed to be valid
    ; - CS, DS, ES, FS, GS are valid segment selectors

    ; Set up a valid stack
    mov esp, _boot_stack_pointer

    ; Call kernel_main (C function)
    call kernel_main

    ; Infinite halt loop (should never reach here)
.halt_loop:
    hlt
    jmp .halt_loop
