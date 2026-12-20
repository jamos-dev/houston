; Houston - PIC (8259A) interrupt stubs for IRQ0-15
;
; IRQ mapping after PIC remap:
;   IRQ0-7  → IDT[32..39]  (master PIC)
;   IRQ8-15 → IDT[40..47]  (slave PIC)
;
; Each stub pushes a placeholder error code (0) and vector number,
; then jumps to the common stub which saves registers and calls C handler.

global pic_stub_0
global pic_stub_1
global pic_stub_2
global pic_stub_3
global pic_stub_4
global pic_stub_5
global pic_stub_6
global pic_stub_7
global pic_stub_8
global pic_stub_9
global pic_stub_10
global pic_stub_11
global pic_stub_12
global pic_stub_13
global pic_stub_14
global pic_stub_15
global pic_stub_common

extern pic_handler

; Vector base (after remap)
PIC_VECTOR_SHIFT equ 32

; ---- Individual IRQ stubs ----

pic_stub_0:
    push 0
    push PIC_VECTOR_SHIFT + 0
    jmp pic_stub_common

pic_stub_1:
    push 0
    push PIC_VECTOR_SHIFT + 1
    jmp pic_stub_common

pic_stub_2:
    push 0
    push PIC_VECTOR_SHIFT + 2
    jmp pic_stub_common

pic_stub_3:
    push 0
    push PIC_VECTOR_SHIFT + 3
    jmp pic_stub_common

pic_stub_4:
    push 0
    push PIC_VECTOR_SHIFT + 4
    jmp pic_stub_common

pic_stub_5:
    push 0
    push PIC_VECTOR_SHIFT + 5
    jmp pic_stub_common

pic_stub_6:
    push 0
    push PIC_VECTOR_SHIFT + 6
    jmp pic_stub_common

pic_stub_7:
    push 0
    push PIC_VECTOR_SHIFT + 7
    jmp pic_stub_common

pic_stub_8:
    push 0
    push PIC_VECTOR_SHIFT + 8
    jmp pic_stub_common

pic_stub_9:
    push 0
    push PIC_VECTOR_SHIFT + 9
    jmp pic_stub_common

pic_stub_10:
    push 0
    push PIC_VECTOR_SHIFT + 10
    jmp pic_stub_common

pic_stub_11:
    push 0
    push PIC_VECTOR_SHIFT + 11
    jmp pic_stub_common

pic_stub_12:
    push 0
    push PIC_VECTOR_SHIFT + 12
    jmp pic_stub_common

pic_stub_13:
    push 0
    push PIC_VECTOR_SHIFT + 13
    jmp pic_stub_common

pic_stub_14:
    push 0
    push PIC_VECTOR_SHIFT + 14
    jmp pic_stub_common

pic_stub_15:
    push 0
    push PIC_VECTOR_SHIFT + 15
    jmp pic_stub_common

; ---- Common stub ----
pic_stub_common:
    pushad
    cld

    ; Preserve the frame address across the C call.
    mov ebx, esp

    ; Align ESP to 16 bytes before CALL.
    and esp, -16
    sub esp, 12
    push ebx

    call pic_handler

    ; Discard the argument and alignment padding.
    mov esp, ebx

    popad
    add esp, 8
    iret
