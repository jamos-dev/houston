/* Houston - Interrupt Descriptor Table implementation */

#include "idt.h"
#include "pic.h"
#include "printk.h"
#include "cpu.h"

/* IDT table — 256 entries */
static struct idt_entry idt[IDT_ENTRIES];

/* IDT pointer for lidt */
struct idt_ptr idt_ptr;

/* ASM stubs for exception handlers:
 * de — Divide Error (vector 0)
 * ud — Invalid Opcode (vector 6)
 * gp — General Protection Fault (vector 13)
 * pf — Page Fault (vector 14)
 */
extern void idt_stub_de(void);
extern void idt_stub_ud(void);
extern void idt_stub_gp(void);
extern void idt_stub_pf(void);

/* ASM stubs for PIC IRQ handlers (IRQ0-15 → IDT[32..47]) */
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

/* Called by ASM stubs */
extern void idt_handler(struct interrupt_frame *frame, unsigned int vector);

/* Called by PIC ASM stubs */
extern void pic_handler(struct interrupt_frame *frame, unsigned int vector);

/* Set a single IDT entry */
static void idt_set_gate(unsigned char vector, unsigned int base, unsigned short selector, unsigned char attr) {
    idt[vector].base_low    = base & LOW16_MASK;
    idt[vector].base_high   = (base >> 16) & LOW16_MASK;
    idt[vector].selector    = selector;
    idt[vector].zero        = 0;
    idt[vector].type_attr   = attr;
}

/* Exception handlers */
static void divide_error_handler(struct interrupt_frame *frame) {
    printk("FATAL: Divide Error (Vector 0)\n");
    printk("  EIP: 0x%x  SS: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->ss, frame->eflags);
    cpu_halt();
}

static void invalid_opcode_handler(struct interrupt_frame *frame) {
    printk("FATAL: Invalid Opcode (Vector 6)\n");
    printk("  EIP: 0x%x  SS: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->ss, frame->eflags);
    cpu_halt();
}

static void general_protection_handler(struct interrupt_frame *frame) {
    printk("FATAL: General Protection Fault (Vector 13)\n");
    printk("  EIP: 0x%x  SS: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->ss, frame->eflags);
    cpu_halt();
}

static void page_fault_handler(struct interrupt_frame *frame) {
    printk("FATAL: Page Fault (Vector 14)\n");
    printk("  EIP: 0x%x  SS: 0x%x  EFLAGS: 0x%x\n",
           frame->eip, frame->ss, frame->eflags);
    cpu_halt();
}

/* Dispatch exceptions and IRQs by vector number */
void idt_handler(struct interrupt_frame *frame, unsigned int vector) {
    switch (vector) {
        case IDT_VECTOR_DIVIDE_ERROR:      divide_error_handler(frame); break;
        case IDT_VECTOR_INVALID_OPCODE:    invalid_opcode_handler(frame); break;
        case IDT_VECTOR_GENERAL_PROTECT:   general_protection_handler(frame); break;
        case IDT_VECTOR_PAGE_FAULT:        page_fault_handler(frame); break;
        default:
            /* Check if this is a PIC IRQ (vector 32-47) */
            if (vector >= PIC_VECTOR_SHIFT && vector < PIC_VECTOR_SHIFT + 16) {
                pic_handler(frame, vector);
            } else {
                printk("Unhandled interrupt %d\n", vector);
                cpu_halt();
            }
            break;
    }
}

/* Initialize and load IDT */
void idt_init(void) {
    printk("Initializing IDT...\n");

    /* Register exception handlers */
    idt_set_gate(IDT_VECTOR_DIVIDE_ERROR,      (unsigned int)idt_stub_de,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_INVALID_OPCODE,    (unsigned int)idt_stub_ud,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_GENERAL_PROTECT,   (unsigned int)idt_stub_gp,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_PAGE_FAULT,        (unsigned int)idt_stub_pf,  GDT_CODE_SELECTOR, IDT_TRAP_GATE_RING0);

    /* Load IDT */
    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base  = (unsigned int)&idt;
    idt_ptr.reserved = 0;

    idt_load(&idt_ptr);

    printk("IDT initialized OK\n");
}

/* Register PIC handlers in IDT[32..47]
 * Must be called after pic_init() and idt_init().
 */
void idt_register_pic(void) {
    /* Master PIC: IRQ0-7 → IDT[32..39] */
    idt_set_gate(PIC_VECTOR_SHIFT + 0,  (unsigned int)pic_stub_0,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 1,  (unsigned int)pic_stub_1,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 2,  (unsigned int)pic_stub_2,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 3,  (unsigned int)pic_stub_3,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 4,  (unsigned int)pic_stub_4,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 5,  (unsigned int)pic_stub_5,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 6,  (unsigned int)pic_stub_6,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 7,  (unsigned int)pic_stub_7,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);

    /* Slave PIC: IRQ8-15 → IDT[40..47] */
    idt_set_gate(PIC_VECTOR_SHIFT + 8,  (unsigned int)pic_stub_8,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 9,  (unsigned int)pic_stub_9,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 10, (unsigned int)pic_stub_10, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 11, (unsigned int)pic_stub_11, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 12, (unsigned int)pic_stub_12, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 13, (unsigned int)pic_stub_13, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 14, (unsigned int)pic_stub_14, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(PIC_VECTOR_SHIFT + 15, (unsigned int)pic_stub_15, GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
}
