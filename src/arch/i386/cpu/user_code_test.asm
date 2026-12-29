; Position-independent test image. Copy [start, end) as bytes, never CALL it.
bits 32
section .rodata
global user_test_wait_irq, user_test_resumed, user_test_return_hlt
global user_test_start, user_test_hlt, user_test_cli, user_test_sti
global user_test_cr3, user_test_in, user_test_load_dx, user_test_ds, user_test_end

global user_test_kernel_read, user_test_heap_write, user_test_code_write
global user_test_guard_write, user_test_directory_read

user_test_start:
    mov eax, 10
    mov ebx, 20
    add eax, ebx
    push eax
    pop ecx

; Any unexpected fall-through must fault with #UD, never pass the next case.
user_test_hlt:
    hlt
    ud2
user_test_cli:
    cli
    ud2
user_test_sti:
    sti
    ud2
user_test_cr3:
    mov eax, cr3
    ud2
user_test_in:
    in al, 0x64      ; PS/2 controller status port
    ud2
user_test_load_dx:
    mov dx, 0x10     ; GDT kernel data selector
user_test_ds:
    mov ds, dx
    ud2

; The test handler supplies the next linear address in saved EDI.
; EAX, EBX and ECX retain the original arithmetic and stack results.
user_test_kernel_read:
    mov edx, [edi]
    ud2
user_test_heap_write:
    mov [edi], eax
    ud2
user_test_code_write:
    mov [edi], eax
    ud2
user_test_guard_write:
    mov [edi], eax
    ud2
user_test_directory_read:
    mov edx, [edi]
    ud2

; IRQ0 can arrive immediately after IRETD or between loop iterations.
user_test_wait_irq:
    ; SS:[ESP-8] changes only after the first timer tick. Keep EFLAGS intact.
    jmp dword [esp-8]
user_test_resumed:
    ; Record all four selectors without touching GPRs, ESP or flags.
    mov [esp-8], ds
    mov [esp-10], es
    mov [esp-12], fs
    mov [esp-14], gs
user_test_return_hlt:
    hlt
    ud2
global user_test_syscall, user_test_denied_int
user_test_syscall:
    int 0x80                ; The test driver supplies EAX, EBX and ECX.
user_test_denied_int:
    int 0x20                ; PIC gate must still reject Ring 3.
    ud2
global user_test_message
user_test_message:
    db 'Hello from Ring 3!'
user_test_end:

; Kernel helper outside the copied user image.
; i386 cdecl, no arguments. Returns zero-extended SS in EAX. Clobbers flags.
section .text
global ring3_test_read_ss
ring3_test_read_ss:
    xor eax, eax
    mov ax, ss
    ret
