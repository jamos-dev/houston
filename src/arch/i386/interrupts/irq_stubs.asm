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
global pic_send_eoi

extern pic_handler

; Vector base (after remap)
PIC_VECTOR_SHIFT equ 32

; PIC I/O ports
PIC1_PORT    equ 0x20
PIC1_DATA    equ 0x21
PIC2_PORT    equ 0xA0
PIC2_DATA    equ 0xA1

; EOI command
PIC_EOI      equ 0x20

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
; Saves registers, calls C handler, restores, sends EOI, iret.
;
; Stack at entry (from stub):
;   [ESP]    = vector number (32-47)
;   [ESP+4]  = error code placeholder (0)
;   [ESP+8]  = EIP (pushed by CPU)
;   [ESP+12] = CS (pushed by CPU)
;   [ESP+16] = EFLAGS (pushed by CPU)

pic_stub_common:
    ; Get return address for offset calculation
    call get_eip
get_eip:
    pop eax
    push eax

    ; Save all general-purpose registers
    push edi
    push esi
    push ebp
    push ebx
    push edx
    push ecx
    push eax            ; EIP (saved from get_eip trick)

    ; Save SS and EFLAGS
    push ss
    pushfd

    ; Stack layout at this point:
    ;   [ESP]    = EFLAGS (from pushfd)
    ;   [ESP+4]  = SS
    ;   [ESP+8]  = EIP (from get_eip trick)
    ;   [ESP+12] = EAX
    ;   [ESP+16] = ECX
    ;   [ESP+20] = EDX
    ;   [ESP+24] = EBX
    ;   [ESP+28] = EBP
    ;   [ESP+32] = ESI
    ;   [ESP+36] = EDI
    ;   [ESP+40] = vector number
    ;   [ESP+44] = error code placeholder

    ; Prepare arguments for pic_handler(frame, vector)
    mov eax, [esp+40]   ; vector
    mov edx, esp        ; interrupt_frame points to EFLAGS
    push eax            ; vector argument
    push edx            ; frame argument

    call pic_handler
    add esp, 8          ; clean up arguments

    ; Restore registers
    popfd
    pop ss
    pop eax
    pop ecx
    pop edx
    pop ebx
    pop ebp
    pop esi
    pop edi

    ; Skip vector number + error code placeholder
    add esp, 8

    ; Send EOI to PIC (must be done before iret)
    ; Determine if this is a slave IRQ (vector >= 40)
    cmp eax, PIC_VECTOR_SHIFT + 8
    jb .master_irq
    ; Slave IRQ: send EOI to slave first
    mov dx, PIC2_PORT
    mov al, PIC_EOI
    out dx, al
.master_irq:
    ; Master IRQ (or slave, already sent slave EOI)
    mov dx, PIC1_PORT
    mov al, PIC_EOI
    out dx, al

    ; Return from interrupt
    iret
