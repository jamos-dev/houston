/* Houston - PIC (8259A) initialization and management */

#include "pic.h"
#include "pit.h"
#include "idt.h"
#include "io.h"
#include "printk.h"
#include "cpu.h"

/* Function pointer array for IRQ handlers.
 * Each entry is called when the corresponding IRQ fires.
 * NULL means no handler is registered.
 */
static irq_handler_t irq_handlers[PIC_MAX_IRQ + 1];

/* Register a handler for a specific IRQ */
void pic_register_handler(unsigned int irq, irq_handler_t handler) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }
    irq_handlers[irq] = handler;
}

/* Called by ASM stubs when an IRQ fires.
 * Dispatches to the registered handler, or prints a message if none.
 *
 * The ASM stub has already saved registers and pushed (frame, vector)
 * on the stack before calling this function.
 */
void pic_handler(struct interrupt_frame *frame, unsigned int vector) {
    /* frame is available for debugging (EIP, EFLAGS, registers) */
    (void)frame;

    unsigned int irq = vector - PIC_VECTOR_SHIFT;

    if (irq > PIC_MAX_IRQ) {
        printk("Invalid IRQ vector %d\n", vector);
        cpu_halt();
        return;
    }

    if (irq_handlers[irq]) {
        irq_handlers[irq]();
    } else {
        printk("Unhandled IRQ %d (vector %d)\n", irq, vector);
    }
}

void pic_init(void) {
    printk("Initializing PIC...");

    /* Mask all IRQs before initialization to prevent spurious interrupts */
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);

    /* ---- ICW1: Initialize command ----
     * Bit 4 (IC4):  1 = expect ICW4
     * Bit 3 (SNGL): 0 = cascade mode (master + slave)
     * Bit 2 (IM4):  0 = not relevant when ICW4 not expected
     * Bit 0 (LTIM): 0 = edge-triggered (we'll use level later if needed)
     */
    outb(PIC1_PORT, 0x11);
    io_wait();
    outb(PIC2_PORT, 0x11);
    io_wait();

    /* ---- ICW2: Vector base address ----
     * Sets the base IRQ vector number.
     * Master IRQ0 -> IDT[PIC_VECTOR_SHIFT] = IDT[32]
     * Slave IRQ8 -> IDT[PIC_VECTOR_SHIFT + 8] = IDT[40]
     * Remap avoids conflict with CPU exceptions (vectors 0-15).
     */
    outb(PIC1_DATA, PIC_VECTOR_SHIFT);        /* 0x20 = 32 */
    io_wait();
    outb(PIC2_DATA, PIC_VECTOR_SHIFT + 8);    /* 0x28 = 40 */
    io_wait();

    /* ---- ICW3: Cascade configuration ----
     * Master: bit mask indicating which IRQ line slave is connected to.
     *         Slave is on IRQ2 -> bit 2 = 4 = 0x04
     * Slave:  cascade identity (bit position on master).
     *         Connected to IRQ2 -> identity = 4 (0x04).
     */
    outb(PIC1_DATA, 0x04);  /* slave on IRQ2 */
    io_wait();
    outb(PIC2_DATA, 0x04);  /* cascade ID = 2 (bit 1 in ICW3 encoding) */
    io_wait();

    /* ---- ICW4: Operating mode ----
     * Bit 0 (SFNM): 0 = normal fully nested mode
     * Bit 1 (UV):   0 = unnormalized priority mode
     * Bit 2 (ADM):  1 = 8086 mode (required for x86)
     * Bit 3 (BUF):  0 = not master in buffered mode
     * Bit 4 (EMS):  0 = interrupt auto-end mode (not EOI mode)
     */
    outb(PIC1_DATA, 0x01);  /* 8086 mode */
    io_wait();
    outb(PIC2_DATA, 0x01);  /* 8086 mode */
    io_wait();

    /* Unmask all IRQs -- IRQs are enabled by default.
     * Use pic_mask_irq() / pic_unmask_irq() to control individually.
     */
    outb(PIC1_DATA, 0x00);  /* unmask IRQ0-7 */
    outb(PIC2_DATA, 0x00);  /* unmask IRQ8-15 */

    /* Register timer handler for IRQ0 (PIT) */
    pic_register_handler(0, timer_handler);

    printk(" OK (master+slave)\n");
}

void pic_mask_irq(unsigned int irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    unsigned char mask = inb(irq < 8 ? PIC1_DATA : PIC2_DATA);
    mask |= (1 << (irq % 8));
    outb(irq < 8 ? PIC1_DATA : PIC2_DATA, mask);
}

void pic_unmask_irq(unsigned int irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    unsigned char mask = inb(irq < 8 ? PIC1_DATA : PIC2_DATA);
    mask &= ~(1 << (irq % 8));
    outb(irq < 8 ? PIC1_DATA : PIC2_DATA, mask);
}

void pic_send_eoi(unsigned int irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    /* Slave IRQ: send EOI to slave first, then to master.
     * The master's IRQ2 line stays low until slave sends EOI.
     */
    if (irq >= 8) {
        outb(PIC2_PORT, PIC_EOI);
    }
    outb(PIC1_PORT, PIC_EOI);
}
