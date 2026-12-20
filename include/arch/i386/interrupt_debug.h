/* Houston - Debug functions */

#ifndef DEBUG_INTERRUPT_FRAME_H
#define DEBUG_INTERRUPT_FRAME_H

#include <stdint.h>
#include "arch/i386/idt.h"

void debug_print_interrupt_frame(const struct interrupt_frame *frame);

#endif /* DEBUG__H */
