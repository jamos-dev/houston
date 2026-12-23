/* Houston - PIT (Programmable Interval Timer) implementation */

#include "arch/i386/pit.h"
#include "kernel/thread.h"
#include "arch/i386/io.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"
#include <stdint.h>

/* Global tick counter, incremented on each IRQ0. */
static volatile uint32_t tick_count = 0;

/* Timer IRQ0 handler — increments tick counter. */
void timer_handler(void) {
    tick_count++;
    scheduler_tick();
}

uint32_t pit_get_ticks(void) {
    return tick_count;
}

/* Initialize PIT channel 0 for 100 Hz square wave.
 * Writes command byte (mode 3) then 16-bit divisor. */
void pit_init(void) {
    outb(PIT_COMMAND, PIT_MODE);
    outb(PIT_CHANNEL0_DATA, PIT_DIVISOR & 0xFF);        /* LSB */
    outb(PIT_CHANNEL0_DATA, (PIT_DIVISOR >> 8) & 0xFF); /* MSB */
    printk("PIT initialized OK\n");
}

/* Spin-wait delay in milliseconds using tick_count.
 * Unsigned subtraction handles counter overflow correctly. */
void pit_delay(uint32_t milliseconds) {
    uint32_t start = tick_count;
    uint32_t ticks = (milliseconds * PIT_HZ) / 1000;

    while (tick_count - start < ticks) {
        /* IRQ0 continues to fire and increment tick_count */
    }
}
