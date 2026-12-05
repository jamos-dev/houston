/* Houston - PIC (8259A) interrupt controller */

#ifndef PIC_H
#define PIC_H

#include "idt.h"

/* Master PIC (IRQ0-7) */
#define PIC1_PORT         0x20
#define PIC1_DATA         0x21

/* Slave PIC (IRQ8-15) */
#define PIC2_PORT         0xA0
#define PIC2_DATA         0xA1

/* Remap vector base — IDT index where PIC IRQs start */
#define PIC_VECTOR_SHIFT   32

/* Maximum IRQ supported */
#define PIC_MAX_IRQ       15

/* EOI (End of Interrupt) command */
#define PIC_EOI           0x20

/* IRQ handler function type */
typedef void (*irq_handler_t)(void);

/* Initialize both master and slave PIC */
void pic_init(void);

/* Mask (disable) a specific IRQ */
void pic_mask_irq(unsigned int irq);

/* Unmask (enable) a specific IRQ */
void pic_unmask_irq(unsigned int irq);

/* Called by ASM stubs when an IRQ fires */
void pic_handler(struct interrupt_frame *frame, unsigned int vector);

/* Send EOI to the correct PIC for the given IRQ */
void pic_send_eoi(unsigned int irq);

#endif /* PIC_H */
