/* Houston - PIT (Programmable Interval Timer) initialization and management */

#ifndef PIT_H
#define PIT_H

#include <stdint.h>

/* PIT command port */
#define PIT_COMMAND         0x43

/* PIT channel 0 data port */
#define PIT_CHANNEL0_DATA   0x40

/* Input clock frequency of 8253 PIT */
#define PIT_INPUT_FREQ      1193182

/* Timer frequency in Hz (100 Hz = 10 ms per tick) */
#define PIT_HZ              100

/* Divisor to achieve PIT_HZ frequency */
#define PIT_DIVISOR         (PIT_INPUT_FREQ / PIT_HZ)

/* Mode 3: square wave generator, binary count, LSB then MSB */
#define PIT_MODE            0x36

/* Initialize PIT channel 0 for 100 Hz interrupts */
void pit_init(void);

/* Timer IRQ0 handler — called by PIC dispatcher */
void timer_handler(void);

/* Snapshot of delivered IRQ0 ticks, wrapping modulo 2^32. */
uint32_t pit_get_ticks(void);

/* Spin-wait delay in milliseconds */
void pit_delay(uint32_t milliseconds);

#endif /* PIT_H */
