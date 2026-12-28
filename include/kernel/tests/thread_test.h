#ifndef HOUSTON_THREAD_TEST_H
#define HOUSTON_THREAD_TEST_H

void thread_run_tests(void);

#ifdef THREAD_TESTS
#include <stdbool.h>
#include <stdint.h>

/* i386 cdecl, Ring 0, IF=DF=0. Yield with seed-based register markers.
 * Returns false on register, flag or alignment mismatch. A damaged ESP
 * cannot safely return. Preserves EBP, EBX, ESI and EDI, clobbers EAX,
 * ECX, EDX and arithmetic flags. */
bool thread_test_yield(uint32_t seed);

/* Same ABI and checks as thread_test_yield. Block with allow_idle=true.
 * Requires a configured wake IRQ and no other ready threads. */
bool thread_test_idle_round(uint32_t seed);

/* i386 cdecl, Ring 0, IF=DF=0 on entry and return. Wait for one IRQ.
 * Return true in EAX if ESP, GPRs, IF, DF and four null data selectors survived. Preserve other GPRs. */
bool thread_test_irq(void);

/* Non-returning i386 cdecl thread entry. IF=1, DF=0. Uses all GPRs and
 * a private PUSHAD snapshot. arg points to a writable uint32_t counter.
 * Increments it on success, leaves it at zero on marker failure. */
void thread_test_spin(void *arg);

/* Called after an empty Idle scan with IF clear. */
void thread_test_before_halt(void);

/* Inspect the private Idle descriptor and its six-word startup frame. */
bool thread_test_idle_context(void);
struct thread *thread_test_pick_next(void);

/* Initialized scheduler, IF=DF=0. Only rejection returns (false).
 * Arm a wake IRQ first if no ordinary peer is ready. */
bool thread_test_terminate(void);

/* Explicit collection on the running stack, IF=DF=0, outside IRQs.
 * Discard all references to terminated workers before calling. */
void thread_test_reap(void);

/* Test-only blocking transfer. Preserve IF. Return false on rejection,
 * true on resumption. Set allow_idle only with a wake IRQ armed. */
bool thread_test_block(bool allow_idle);

/* Run the real selector on isolated descriptors without changing live state. */
struct thread *thread_test_select(struct thread *head, struct thread *current,
                                  struct thread *idle);
#endif

#endif /* HOUSTON_THREAD_TEST_H */
