; Houston - Entry point for i386 kernel
; Multiboot 1 compliant

extern kernel_main

section .multiboot_header
align 4
    dd 0x1badb002        ; Multiboot magic
    dd 0x00000003        ; Multiboot flags: align modules, request memory info
    dd -(0x1badb002 + 0x00000003)  ; Checksum (magic + flags + checksum = 0)

section .text.global.entry
global entry
extern _boot_stack_pointer
extern kernel_main

entry:
    ; Multiboot 1 guarantees on entry:
    ; - EAX = 0x2BADB002 (magic number)
    ; - EBX = pointer to Multiboot Information Structure
    ; - EBX is 4-byte aligned
    ; - CS, DS, ES, FS, GS are valid segment selectors
    ; - ESP is NOT guaranteed to be valid

    ; Set up a valid stack (16-byte aligned)
    mov esp, _boot_stack_pointer

    ; Leave ESP aligned to 16 bytes before CALL after two 4-byte arguments.
    sub esp, 8

    ; Save multiboot magic and info for kernel_main
    push ebx               ; mbi_ptr
    push eax               ; magic

    ; Call kernel_main(magic, mbi_ptr)
    call kernel_main

    ; Discard both arguments and alignment padding
    add esp, 16

    ; Infinite halt loop (should never reach here)
.halt_loop:
    hlt
    jmp .halt_loop
