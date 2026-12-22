#ifndef HOUSTON_KEYBOARD_H
#define HOUSTON_KEYBOARD_H

#include <stdbool.h>

/* Call once after PIC and IDT setup with IF clear and IRQ1 masked.
 * Requires a firmware-configured PS/2 keyboard. On success only the
 * IRQ1 mask bit changes. The caller decides when to enable interrupts.
 */
bool keyboard_init(void);

/* Remove the oldest character without waiting. Preserve the caller's IF.
 * On a single CPU, masking interrupts excludes the IRQ1 producer.
 * Return false for a null pointer or empty queue, leaving output unchanged.
 */
bool keyboard_try_read(char *out);

#endif
