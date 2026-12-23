; Houston - cooperative i386 cdecl switch, Ring 0, IF=0 and DF=0.
; See arch/i386/context.h for the caller's stack and interrupt contract.
bits 32
section .text
global context_switch

context_switch:
    ; Read both arguments before changing ESP. [esp] holds the return EIP.
    mov eax, [esp + 4]      ; &outgoing->saved_esp
    mov edx, [esp + 8]      ; incoming->saved_esp

    push ebp
    push ebx
    push esi
    push edi

    mov [eax], esp
    mov esp, edx

    ; From here all stack reads belong to the incoming thread.
    pop edi
    pop esi
    pop ebx
    pop ebp
    ret

; Emergency return from the trampoline. No C stack frame is available.
global thread_fallback
thread_fallback:
    cli
.halt:
    hlt
    jmp .halt
