/* Houston - CPU control functions */

#ifndef CPU_H
#define CPU_H

#include <stdint.h>

/* Halt the CPU indefinitely */
void cpu_halt(void);

/* NASM, i386 cdecl, Ring 0. Controls maskable IRQs on this CPU only. */
void cpu_interrupts_enable(void);
void cpu_interrupts_disable(void);

/* Save the EFLAGS image and clear IF. Restore only IF, in reverse nesting order. */
uint32_t cpu_interrupts_save(void);
void cpu_interrupts_restore(uint32_t flags);

#endif /* CPU_H */
