/* Houston - PC reset via the i8042 controller */

#ifndef ARCH_I386_REBOOT_H
#define ARCH_I386_REBOOT_H

/* Ring 0. Returns only if the input buffer stays busy, with IF restored.
 * After sending the reset pulse the CPU waits indefinitely with IF clear.
 */
void cpu_reboot(void);

#endif
