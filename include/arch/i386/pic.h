/* Houston - PIC (8259A) interrupt controller */

#ifndef PIC_H
#define PIC_H

#include <stdint.h>
#include "arch/i386/idt.h"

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

/* Call with IF clear. Both functions leave all 16 IRQ lines masked. */
void pic_init(void);
void pic_mask_all(void);
void pic_mask_irq(uint32_t irq);
void pic_unmask_irq(uint32_t irq);
void pic_handler(struct interrupt_frame *frame);
void pic_send_eoi(uint32_t irq);
void pic_register_handler(uint32_t irq, irq_handler_t handler);

#endif /* PIC_H */
