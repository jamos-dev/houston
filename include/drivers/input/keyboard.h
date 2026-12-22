#ifndef HOUSTON_KEYBOARD_H
#define HOUSTON_KEYBOARD_H

#include <stdbool.h>

/* Call once after PIC and IDT setup with IF clear and IRQ1 masked.
 * Requires a firmware-configured PS/2 keyboard. On success only the
 * IRQ1 mask bit changes. The caller decides when to enable interrupts.
 */
bool keyboard_init(void);

#endif
