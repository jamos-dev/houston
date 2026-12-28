#ifndef HOUSTON_I386_USER_MODE_H
#define HOUSTON_I386_USER_MODE_H

#include <stdint.h>

/* i386 cdecl, Ring 0, interrupts disabled, TR and IDT ready.
 * Transfer to mapped user CS:entry and SS:stack_top. The data selector
 * supplies SS, DS, ES, FS and GS. Clears other GPRs and leaves IF clear.
 * Never resumes the caller. TSS.ESP0 may reuse the abandoned boot stack.
 */
void user_mode_enter(uint32_t entry, uint32_t stack_top, uint32_t code_selector,
                     uint32_t data_selector) __attribute__((noreturn));

#endif /* HOUSTON_I386_USER_MODE_H */
