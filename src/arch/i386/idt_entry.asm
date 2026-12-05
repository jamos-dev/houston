; Houston - IDT interrupt gate stubs for i386 kernel
;
; Exception vector mnemonics (Intel architecture manual):
;   DE  - Divide Error (vector 0) - no error code from CPU
;   UD  - Invalid Opcode (vector 6) - no error code from CPU
;   GP  - General Protection Fault (vector 13) - error code from CPU
;   PF  - Page Fault (vector 14) - error code from CPU

; Vector numbers for stub selection
VECTOR_DIVIDE_ERROR       equ 0
VECTOR_INVALID_OPCODE     equ 6
VECTOR_GENERAL_PROTECT    equ 13
VECTOR_PAGE_FAULT         equ 14

global idt_stub_de
global idt_stub_ud
global idt_stub_gp
global idt_stub_pf
global idt_stub_common
global idt_load

extern idt_handler

; Divide Error and Invalid Opcode - no error code from CPU
; Push error code placeholder, then vector, then jump to common stub
idt_stub_de:
    push 0                  ; error code placeholder (0)
    push VECTOR_DIVIDE_ERROR ; vector number
    jmp idt_stub_common

idt_stub_ud:
    push 0                  ; error code placeholder (0)
    push VECTOR_INVALID_OPCODE ; vector number
    jmp idt_stub_common

; General Protection and Page Fault - CPU already pushed error code
; Just push vector number, then jump to common stub
idt_stub_gp:
    push VECTOR_GENERAL_PROTECT ; vector number
    jmp idt_stub_common

idt_stub_pf:
    push VECTOR_PAGE_FAULT      ; vector number
    jmp idt_stub_common

; Common interrupt handler stub
;
; Стек при входе (сверху вниз):
;   Для DE/UD: [esp+0] = vector, [esp+4] = 0 (placeholder)
;   Для GP/PF: [esp+0] = vector, [esp+4] = error code (от процессора)
;
; Порядок сохранения регистров — явный, без pusha/pushfd
idt_stub_common:
    ; Сохраняем EIP — текущий EIP после call
    call get_eip
get_eip:
    pop eax                 ; eax = EIP (текущий EIP после pop)
    push eax                ; сохраняем EIP на стек

    ; Сохраняем все GPR
    push edi
    push esi
    push ebp
    push ebx
    push edx
    push ecx
    push eax                ; eax = EIP

    ; Сохраняем SS и EFLAGS
    push ss
    pushfd

    ; Стек сейчас (от вершины):
    ;   [esp+0]  = EFLAGS (pushfd)
    ;   [esp+4]  = SS (push ss)
    ;   [esp+8]  = EIP (push eax после get_eip)
    ;   [esp+12] = EAX
    ;   [esp+16] = ECX
    ;   [esp+20] = EDX
    ;   [esp+24] = EBX
    ;   [esp+28] = EBP
    ;   [esp+32] = ESI
    ;   [esp+36] = EDI
    ;   [esp+40] = vector
    ;   [esp+44] = placeholder/error code

    ; frame = ESP (указатель на interrupt_frame)
    ; vector = [ESP+40]

    mov eax, [esp+40]       ; eax = vector number
    mov edx, esp            ; edx = pointer to interrupt_frame
    push eax                ; push vector as first argument
    push edx                ; push frame as second argument

    call idt_handler
    add esp, 8              ; clean up arguments

    ; Восстанавливаем регистры в обратном порядке
    popfd                   ; restore EFLAGS
    pop ss                  ; restore SS
    pop eax                 ; restore EIP
    pop ecx
    pop edx
    pop ebx
    pop ebp
    pop esi
    pop edi

    ; Очищаем стек от placeholder/error code и vector
    add esp, 8              ; skip vector + placeholder/error code
    iret                    ; return from interrupt

; IDT load function
; void idt_load(struct idt_ptr *ptr)
idt_load:
    mov eax, [esp+4]        ; eax = pointer to idt_ptr
    lidt [eax]              ; load IDT register
    ret
