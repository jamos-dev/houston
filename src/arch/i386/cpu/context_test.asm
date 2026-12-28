; Test-only i386 cdecl probe. See kernel/tests/thread_test.h.
bits 32
global thread_test_yield, thread_test_idle_round
extern thread_test_block
extern thread_yield
extern thread_fallback

IF_DF equ (1 << 9) | (1 << 10)

; Both cdecl calls must preserve the same registers and stack alignment.
%macro CHECK_SWITCH 1
%1:
    push ebp
    push ebx
    push esi
    push edi
    ; 16 bytes of saved registers and 12 bytes of scratch align ESP for CALL.
    sub esp, 12
    mov [esp + 4], esp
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
%ifidni %1, thread_test_idle_round
    mov dword [esp], 1     ; allow_idle, inside the aligned scratch area
    call thread_test_block
    test al, al
    jz .failed
%else
    call thread_yield
%endif

.resumed:
    cmp esp, [esp + 4]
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

%endmacro

CHECK_SWITCH thread_test_yield
CHECK_SWITCH thread_test_idle_round

; One IRQ with all seven registers live and DF set. No C calls until CLD.
global thread_test_irq
thread_test_irq:
    push ds
    push es
    push fs
    push gs
    ; Distinct null selectors exercise entry without usable data segments.
    xor eax, eax
    mov ds, ax
    inc eax
    mov es, ax
    inc eax
    mov fs, ax
    inc eax
    mov gs, ax
    pushad
    push esp
    mov eax, 1
    mov ebx, 2
    mov ecx, 3
    mov edx, 4
    mov esi, 5
    mov edi, 6
    mov ebp, 7
    std
    sti
    hlt
    pushfd
    cli
    cld
    and dword [esp], IF_DF
    cmp dword [esp], IF_DF
    jne .failed
    cmp eax, 1
    jne .failed
    cmp ebx, 2
    jne .failed
    cmp ecx, 3
    jne .failed
    cmp edx, 4
    jne .failed
    cmp esi, 5
    jne .failed
    cmp edi, 6
    jne .failed
    cmp ebp, 7
    jne .failed
    mov ax, ds
    test ax, ax
    jnz .failed
    mov ax, es
    cmp ax, 1
    jne .failed
    mov ax, fs
    cmp ax, 2
    jne .failed
    mov ax, gs
    cmp ax, 3
    jne .failed
    mov eax, 1
    jmp .done
.failed:
    xor eax, eax
.done:
    add esp, 8
    cmp esp, [esp - 4]
    jne thread_fallback
    mov [esp + 28], eax    ; POPAD returns the result in EAX
    popad
    pop gs
    pop fs
    pop es
    pop ds
    ret

; A private stack snapshot makes the markers specific to this worker.
; PUSHAD saves the pre-push ESP at offset 12 and the argument is at 36.
global thread_test_spin
thread_test_spin:
    mov edi, [esp + 4]
    lea eax, [edi + 1]
    lea ebx, [edi + 2]
    lea ecx, [edi + 3]
    lea edx, [edi + 4]
    lea esi, [edi + 5]
    mov ebp, esp
    pushad
.loop:
    cmp edi, [esp + 36]
    jne .failed
    cmp ebp, [esp + 12]
    jne .failed
    cmp eax, [esp + 28]
    jne .failed
    cmp ebx, [esp + 16]
    jne .failed
    cmp ecx, [esp + 24]
    jne .failed
    cmp edx, [esp + 20]
    jne .failed
    cmp esi, [esp + 4]
    jne .failed
    inc dword [edi]
    jmp .loop
.failed:
    ; Publish failure using the original argument, then wait for preemption.
    mov edi, [esp + 36]
    mov dword [edi], 0
.stopped:
    jmp .stopped
