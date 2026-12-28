#ifndef HOUSTON_RING3_TEST_H
#define HOUSTON_RING3_TEST_H

#include <stdbool.h>
#include "arch/i386/idt.h"

/* Run once after user stack setup with IRQs disabled. Returns only on failure. */
void ring3_run_tests(void);

/* Pass the saved CR2 for #PF and zero for #GP. Only verified faults resume. */
bool ring3_handle_fault(struct interrupt_frame *frame, uint32_t address);

/* Inspect each timer frame after the PIT handler and PIC EOI. */
void ring3_check_irq0(const struct interrupt_frame *frame);

#endif /* HOUSTON_RING3_TEST_H */
