; Test-only i386 cdecl probe. See kernel/tests/thread_test.h.
bits 32
global thread_test_yield
extern thread_yield
extern thread_fallback

IF_DF equ (1 << 9) | (1 << 10)

thread_test_yield:
    push ebp
    push ebx
    push esi
    push edi
    ; 16 bytes of saved registers and 12 bytes of scratch align ESP for CALL.
    sub esp, 12
    mov [esp], esp
    test esp, 15
    jnz .failed
    pushfd
    pop eax
    test eax, IF_DF
    jnz .failed

    mov ebp, [esp + 32]     ; seed above scratch, saved registers and return EIP
    lea ebx, [ebp + 1]
    lea esi, [ebp + 2]
    lea edi, [ebp + 3]
    call thread_yield

.resumed:
    cmp esp, [esp]
    jne thread_fallback
    pushfd
    pop eax
    test eax, IF_DF
    jnz .failed
    mov edx, [esp + 32]
    cmp ebp, edx
    jne .failed
    inc edx
    cmp ebx, edx
    jne .failed
    inc edx
    cmp esi, edx
    jne .failed
    inc edx
    cmp edi, edx
    jne .failed
    mov eax, 1
    jmp .done
.failed:
    cli
    cld
    xor eax, eax
.done:
    add esp, 12
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret
