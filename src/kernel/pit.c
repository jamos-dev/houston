/* Houston - PIT (Programmable Interval Timer) implementation */

#include "pit.h"
#include "pic.h"
#include "io.h"
#include "cpu.h"
#include "printk.h"
#include <stdint.h>

/* Global tick counter, incremented on each IRQ0.
 * volatile prevents compiler from optimizing out reads/writes.
 */
static volatile uint32_t tick_count = 0;

/* Timer IRQ0 handler — called by PIC dispatcher.
 * Increments tick counter and sends EOI to PIC.
 */
void timer_handler(void) {
    tick_count++;
    pic_send_eoi(0);
}

/* Initialize PIT channel 0 for 100 Hz square wave.
 *
 * The 8253 PIT input clock is 1.193182 MHz.
 * We write a 16-bit divisor to channel 0 in mode 3.
 * The command byte (0x36) tells PIT:
 *   - Channel 0 (bits 7-6 = 00)
 *   - Access LSB then MSB (bits 5-4 = 10)
 *   - Mode 3: square wave generator (bits 3-1 = 110)
 *   - Binary mode (bit 0 = 0)
 *
 * After writing the command, we write the divisor (11931)
 * to channel 0 data port (0x40). PIT automatically reloads
 * the divisor on each cycle.
 */
void pit_init(void) {
    printk("Initializing PIT...");

    /* Write command byte to configure channel 0 */
    outb(PIT_COMMAND, PIT_MODE);

    /* Write divisor LSB then MSB */
    outb(PIT_CHANNEL0_DATA, PIT_DIVISOR & 0xFF);        /* LSB */
    outb(PIT_CHANNEL0_DATA, (PIT_DIVISOR >> 8) & 0xFF); /* MSB */

    printk(" OK (%d Hz)\n", PIT_HZ);
}

/* Spin-wait delay in milliseconds.
 *
 * Uses the global tick_count incremented by IRQ0 handler.
 * Calculates how many ticks correspond to the requested
 * milliseconds and waits until that many ticks have passed.
 *
 * The subtraction (tick_count - start) handles overflow
 * correctly due to unsigned arithmetic wraparound.
 */
void pit_delay(uint32_t milliseconds) {
    uint32_t start = tick_count;
    /* Convert milliseconds to ticks: ticks = ms * Hz / 1000 */
    uint32_t ticks = (milliseconds * PIT_HZ) / 1000;

    while (tick_count - start < ticks) {
        /* Spin wait — IRQ0 continues to fire and increment tick_count */
    }
}
