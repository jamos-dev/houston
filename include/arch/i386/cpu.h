/* Houston - CPU control functions */

#ifndef CPU_H
#define CPU_H

#include <stdint.h>

#define EFLAGS_IF (1u << 9)

/* Halt the CPU indefinitely */
void cpu_halt(void);

/* NASM, i386 cdecl, Ring 0. Controls maskable IRQs on this CPU only. */
void cpu_interrupts_enable(void);
void cpu_interrupts_disable(void);

/* Enter with IF clear, enable IRQs and wait once. Returns with IF set.
 * i386 cdecl, Ring 0, no arguments, preserves general registers.
 */
void cpu_enable_and_halt(void);

/* Save the EFLAGS image and clear IF. Restore only IF, in reverse nesting order. */
uint32_t cpu_interrupts_save(void);
void cpu_interrupts_restore(uint32_t flags);

#endif /* CPU_H */
