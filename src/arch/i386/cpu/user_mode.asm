; One-way i386 cdecl entry from Ring 0. See arch/i386/user_mode.h.
; Boot stack frames are abandoned. The next privilege change uses TSS.ESP0.
bits 32
global user_mode_enter

user_mode_enter:
    cli
    mov eax, [esp + 4]     ; entry
    mov edx, [esp + 8]     ; user stack top
    mov ecx, [esp + 12]    ; user CS
    mov ebx, [esp + 16]    ; user SS and data selectors

    push ebx
    push edx
    push dword 2           ; Reserved bit 1, IF = DF = IOPL = NT = 0
    push ecx
    push eax

    mov ds, bx
    mov es, bx
    mov fs, bx
    mov gs, bx

    ; Do not expose kernel register contents to the test program.
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor edi, edi
    xor ebp, ebp
.enter:
    iretd
