; Houston - CPU control, i386 cdecl, Ring 0 protected mode
; Only save returns a value (EAX). Other routines preserve all GPRs.

EFLAGS_IF equ 1 << 9

global cpu_interrupts_enable
global cpu_enable_and_halt
global cpu_interrupts_disable
global cpu_interrupts_save
global cpu_interrupts_restore

global cpu_halt

; Halt the CPU indefinitely
cpu_halt:
.halt_loop:
    hlt
    jmp .halt_loop

; void cpu_interrupts_enable(void)
; When IF was clear, the STI interrupt shadow covers RET.
cpu_interrupts_enable:
    sti
    ret

; void cpu_enable_and_halt(void)
; Enter with IF clear. STI delays maskable IRQ delivery through HLT.
; Keep these instructions adjacent so a pending IRQ wakes the CPU.
cpu_enable_and_halt:
    sti
    hlt
    ret

; void cpu_interrupts_disable(void)
cpu_interrupts_disable:
    cli
    ret

; uint32_t cpu_interrupts_save(void)
; Return the pre-CLI PUSHFD image. The protected section starts after CLI.
cpu_interrupts_save:
    pushfd
    cli
    pop eax
    ret

; void cpu_interrupts_restore(uint32_t flags)
; After PUSHFD the argument is at [esp+8]. Copy only its IF bit into
; the current flags image, preserving the caller's arithmetic flags.
cpu_interrupts_restore:
    pushfd
    test dword [esp+8], EFLAGS_IF
    jz .clear_if
    or dword [esp], EFLAGS_IF
    popfd
    ret
.clear_if:
    and dword [esp], ~EFLAGS_IF
    popfd
    ret
