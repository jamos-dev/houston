/* Houston - Interrupt Descriptor Table implementation */

#include "idt.h"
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

/* Called by ASM stubs */
extern void idt_handler(struct interrupt_frame *frame, unsigned int vector);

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

/* Dispatch exceptions by vector number */
void idt_handler(struct interrupt_frame *frame, unsigned int vector) {
    switch (vector) {
        case IDT_VECTOR_DIVIDE_ERROR:      divide_error_handler(frame); break;
        case IDT_VECTOR_INVALID_OPCODE:    invalid_opcode_handler(frame); break;
        case IDT_VECTOR_GENERAL_PROTECT:   general_protection_handler(frame); break;
        case IDT_VECTOR_PAGE_FAULT:        page_fault_handler(frame); break;
        default:
            printk("Unhandled interrupt %d\n", vector);
            cpu_halt();
            break;
    }
}

/* Initialize and load IDT */
void idt_init(void) {
    printk("Initializing IDT...\n");

    /* Register exception handlers */
    idt_set_gate(IDT_VECTOR_DIVIDE_ERROR,  (unsigned int)idt_stub_de,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_INVALID_OPCODE,  (unsigned int)idt_stub_ud,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_GENERAL_PROTECT, (unsigned int)idt_stub_gp,  GDT_CODE_SELECTOR, IDT_INT_GATE_RING0);
    idt_set_gate(IDT_VECTOR_PAGE_FAULT,    (unsigned int)idt_stub_pf,  GDT_CODE_SELECTOR, IDT_TRAP_GATE_RING0);

    /* Load IDT */
    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base  = (unsigned int)&idt;
    idt_ptr.reserved = 0;

    idt_load(&idt_ptr);

    printk("IDT initialized OK\n");
}
