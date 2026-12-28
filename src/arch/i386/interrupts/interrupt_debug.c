/* Houston - Interrupt frame debugger implementation */

#include "arch/i386/interrupt_debug.h"
#include "kernel/console/printk.h"

void debug_print_interrupt_frame(const struct interrupt_frame *frame) {
    printk("--- Interrupt Frame ---\n");
    printk("  vector:       0x%08x\n", frame->vector);
    printk("  error_code:   0x%08x\n", frame->err);
    printk("  eflags:       0x%08x\n", frame->eflags);
    printk("  cs:           0x%08x\n", frame->cs & 0xFFFFu);
    if (interrupt_frame_cpl(frame) == 3) {
        const struct user_interrupt_frame *user = (const struct user_interrupt_frame *)frame;
        printk("  user esp:     0x%08x\n", user->user_esp);
        printk("  user ss:      0x%08x\n", user->user_ss & 0xFFFFu);
    }
    printk("  eip:          0x%08x\n", frame->eip);
    printk("  eax:          0x%08x\n", frame->eax);
    printk("  ecx:          0x%08x\n", frame->ecx);
    printk("  edx:          0x%08x\n", frame->edx);
    printk("  ebx:          0x%08x\n", frame->ebx);
    printk("  ebp:          0x%08x\n", frame->ebp);
    printk("  esi:          0x%08x\n", frame->esi);
    printk("  edi:          0x%08x\n", frame->edi);
    printk("-------------------------\n");
}
