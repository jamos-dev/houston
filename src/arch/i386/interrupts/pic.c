/* Houston - PIC (8259A) initialization and management */

#include <stdbool.h>
#ifdef RING3_TESTS
#include "kernel/tests/ring3_test.h"
#endif
#include "kernel/thread.h"
#include "arch/i386/pic.h"
#include "arch/i386/pit.h"
#include "arch/i386/idt.h"
#include "arch/i386/io.h"
#include "kernel/console/printk.h"
#include "arch/i386/cpu.h"

#define PIC_READ_ISR  0x0Bu
#define PIC_ISR_BIT7  0x80u

static irq_handler_t irq_handlers[PIC_MAX_IRQ + 1];

static uint8_t pic_read_isr(uint16_t port) {
    outb(port, PIC_READ_ISR);
    return inb(port);
}

static bool pic_handle_spurious_irq(uint32_t irq) {
    if (irq == 7u) {
        return (pic_read_isr(PIC1_PORT) & PIC_ISR_BIT7) == 0;
    }

    if (irq == 15u) {
        if ((pic_read_isr(PIC2_PORT) & PIC_ISR_BIT7) == 0) {
            /* Only the master's cascade IRQ2 needs EOI. */
            outb(PIC1_PORT, PIC_EOI);
            return true;
        }
    }

    return false;
}

void pic_register_handler(uint32_t irq, irq_handler_t handler) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }
    irq_handlers[irq] = handler;
}

void pic_handler(struct interrupt_frame *frame) {
    uint32_t vector = frame->vector;

    if (vector < PIC_VECTOR_SHIFT || vector > PIC_VECTOR_SHIFT + PIC_MAX_IRQ) {
        printk("Invalid IRQ vector %d\n", vector);
        cpu_halt();
        return;
    }

    uint32_t irq = vector - PIC_VECTOR_SHIFT;

    scheduler_irq_enter();
    if (!pic_handle_spurious_irq(irq)) {
        if (irq_handlers[irq]) {
            irq_handlers[irq]();
        } else {
            printk("Unhandled IRQ %d (vector %d)\n", irq, vector);
        }
        pic_send_eoi(irq);
    }
    /* A resumed thread returns directly to the stub, without another EOI. */
    scheduler_irq_exit(frame->eflags);
#ifdef RING3_TESTS
    if (irq == 0) {
        ring3_check_irq0(frame);
    }
#endif
}

void pic_mask_all(void) {
    /* Each set IMR bit masks one IRQ line. */
    outb(PIC1_DATA, 0xFF);
    outb(PIC2_DATA, 0xFF);
}

void pic_init(void) {
    pic_mask_all();

    outb(PIC1_PORT, 0x11);
    io_wait();
    outb(PIC2_PORT, 0x11);
    io_wait();

    outb(PIC1_DATA, PIC_VECTOR_SHIFT);
    io_wait();
    outb(PIC2_DATA, PIC_VECTOR_SHIFT + 8);
    io_wait();

    outb(PIC1_DATA, 0x04);
    io_wait();
    outb(PIC2_DATA, 0x02);
    io_wait();

    outb(PIC1_DATA, 0x01);
    io_wait();
    outb(PIC2_DATA, 0x01);
    io_wait();

    /* Initialization resets the IMRs. Enable devices explicitly later. */
    pic_mask_all();

    pic_register_handler(0, timer_handler);

    printk("PIC initialized OK\n");
}

void pic_mask_irq(uint32_t irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    uint8_t mask = inb(irq < 8 ? PIC1_DATA : PIC2_DATA);
    mask |= (1 << (irq % 8));
    outb(irq < 8 ? PIC1_DATA : PIC2_DATA, mask);
}

void pic_unmask_irq(uint32_t irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    uint8_t mask = inb(irq < 8 ? PIC1_DATA : PIC2_DATA);
    mask &= ~(1 << (irq % 8));
    outb(irq < 8 ? PIC1_DATA : PIC2_DATA, mask);
}

void pic_send_eoi(uint32_t irq) {
    if (irq > PIC_MAX_IRQ) {
        return;
    }

    if (irq >= 8) {
        outb(PIC2_PORT, PIC_EOI);
    }
    outb(PIC1_PORT, PIC_EOI);
}
