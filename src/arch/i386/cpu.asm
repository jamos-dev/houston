; Houston - CPU halt function

global cpu_halt

; Halt the CPU indefinitely
cpu_halt:
.halt_loop:
    hlt
    jmp .halt_loop
