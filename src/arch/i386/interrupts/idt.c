/* Houston - Interrupt Descriptor Table implementation */

#include "arch/i386/idt.h"
#include "arch/i386/paging.h"
#include "arch/i386/pic.h"
#include "kernel/console/printk.h"
#include "drivers/video/vga.h"
#include "arch/i386/cpu.h"

#include "arch/i386/interrupt_debug.h"
#ifdef RING3_TESTS
#include "kernel/tests/ring3_test.h"
#endif

#define PAGE_FAULT_PRESENT  (1u << 0)
#define PAGE_FAULT_WRITE    (1u << 1)
#define PAGE_FAULT_USER     (1u << 2)

static struct idt_entry idt[IDT_ENTRIES];
struct idt_ptr idt_ptr;

extern void idt_stub_syscall(void);
extern void idt_stub_de(void);
extern void idt_stub_ud(void);
extern void idt_stub_gp(void);
extern void idt_stub_pf(void);

extern void pic_stub_0(void);
extern void pic_stub_1(void);
extern void pic_stub_2(void);
extern void pic_stub_3(void);
extern void pic_stub_4(void);
extern void pic_stub_5(void);
extern void pic_stub_6(void);
extern void pic_stub_7(void);
extern void pic_stub_8(void);
extern void pic_stub_9(void);
extern void pic_stub_10(void);
extern void pic_stub_11(void);
extern void pic_stub_12(void);
extern void pic_stub_13(void);
extern void pic_stub_14(void);
extern void pic_stub_15(void);

static void idt_set_gate(uint8_t vector, uint32_t base, uint16_t selector, uint8_t attr) {
    idt[vector].base_low    = base & LOW16_MASK;
    idt[vector].base_high   = (base >> 16) & LOW16_MASK;
    idt[vector].selector    = selector;
    idt[vector].zero        = 0;
    idt[vector].type_attr   = attr;
}

static void divide_error_handler(struct interrupt_frame *frame) {
    printk("FATAL: Divide Error (Vector 0)\n");
    printk("  EIP: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->eflags);
    debug_print_interrupt_frame(frame);
    cpu_halt();
}

static void invalid_opcode_handler(struct interrupt_frame *frame) {
    printk("FATAL: Invalid Opcode (Vector 6)\n");
    printk("  EIP: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->eflags);
    debug_print_interrupt_frame(frame);
    cpu_halt();
}

static void general_protection_handler(struct interrupt_frame *frame) {
#ifdef RING3_TESTS
    if (ring3_handle_fault(frame, 0)) {
        return;
    }
#endif
    printk("FATAL: General Protection Fault (Vector 13)\n");
    printk("  EIP: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->eflags);
    debug_print_interrupt_frame(frame);
    cpu_halt();
}

static void page_fault_handler(struct interrupt_frame *frame) {
    uint32_t address = paging_read_cr2();
#ifdef RING3_TESTS
    if (ring3_handle_fault(frame, address)) {
        return;
    }
#endif
    uint32_t error = frame->err;

    printk("FATAL: Page Fault (Vector 14)\n\n");
    printk("[PF] Address:    0x%08x\n", address);
    printk("[PF] Error code: 0x%08x\n", error);
    printk("[PF] EIP:        0x%08x\n", frame->eip);
    printk("[PF] CS:         0x%08x\n", frame->cs);
    printk("[PF] EFLAGS:     0x%08x\n\n", frame->eflags);
    printk("[PF] Reason: %s\n", (error & PAGE_FAULT_PRESENT)
           ? "Protection violation" : "Page not present");
    printk("[PF] Access: %s\n", (error & PAGE_FAULT_WRITE) ? "Write" : "Read");
    printk("[PF] Mode:   %s\n\n", (error & PAGE_FAULT_USER) ? "User" : "Supervisor");
    printk("[PF] System halted\n");
    cpu_halt();
}

void idt_handler(struct interrupt_frame *frame) {
    uint32_t vector = frame->vector;

    switch (vector) {
        case IDT_VECTOR_DIVIDE_ERROR:      divide_error_handler(frame); break;
        case IDT_VECTOR_INVALID_OPCODE:    invalid_opcode_handler(frame); break;
        case IDT_VECTOR_GENERAL_PROTECT:   general_protection_handler(frame); break;
        case IDT_VECTOR_PAGE_FAULT:        page_fault_handler(frame); break;
        default:
            if (vector >= PIC_VECTOR_SHIFT && vector < PIC_VECTOR_SHIFT + 16) {
                pic_handler(frame);
            } else {
                printk("Unhandled interrupt %d\n", vector);
                cpu_halt();
            }
            break;
    }
}

#define SYS_WRITE 1u
#define SYS_WRITE_MAX 256u

static int32_t sys_write(uint32_t address, uint32_t length)
{
    if (length == 0) {
        return 0;
    }
    if (length > SYS_WRITE_MAX) {
        return -2;
    }
    if (!paging_user_readable(address, length)) {
        return -3;
    }

    /* On this single CPU the interrupt gate keeps mappings stable until return. */
    const char *buffer = (const char *)(uintptr_t)address;
    for (uint32_t i = 0; i < length; ++i) {
        vga_putchar(buffer[i]);
    }
    return (int32_t)length;
}

/* Called by interrupt_dispatch. POPAD restores the result from the frame. */
void syscall_dispatch(struct interrupt_frame *frame)
{
    if (interrupt_frame_cpl(frame) == 3 && frame->eax == SYS_WRITE) {
        frame->eax = (uint32_t)sys_write(frame->ebx, frame->ecx);
    } else {
        frame->eax = (uint32_t)-1;
    }
}

void idt_init(void) {
    idt_set_gate(IDT_VECTOR_DIVIDE_ERROR,      (uint32_t)idt_stub_de,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_INVALID_OPCODE,    (uint32_t)idt_stub_ud,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_GENERAL_PROTECT,   (uint32_t)idt_stub_gp,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_PAGE_FAULT,        (uint32_t)idt_stub_pf,  GDT_CODE_SELECTOR, IDT_TRAP_GATE_RING0);

    idt_set_gate(IDT_VECTOR_SYSCALL, (uint32_t)idt_stub_syscall, GDT_CODE_SELECTOR, IDT_INT_GATE_RING3);

    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base  = (uint32_t)&idt;
    idt_ptr.reserved = 0;

    idt_load(&idt_ptr);
    printk("IDT initialized OK\n");
}

void idt_register_pic(void) {
    idt_set_gate(PIC_VECTOR_SHIFT + 0,  (uint32_t)pic_stub_0,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 1,  (uint32_t)pic_stub_1,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 2,  (uint32_t)pic_stub_2,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 3,  (uint32_t)pic_stub_3,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 4,  (uint32_t)pic_stub_4,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 5,  (uint32_t)pic_stub_5,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 6,  (uint32_t)pic_stub_6,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 7,  (uint32_t)pic_stub_7,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);

    idt_set_gate(PIC_VECTOR_SHIFT + 8,  (uint32_t)pic_stub_8,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 9,  (uint32_t)pic_stub_9,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 10, (uint32_t)pic_stub_10, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 11, (uint32_t)pic_stub_11, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 12, (uint32_t)pic_stub_12, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 13, (uint32_t)pic_stub_13, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 14, (uint32_t)pic_stub_14, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 15, (uint32_t)pic_stub_15, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
}
