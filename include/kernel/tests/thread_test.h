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

struct thread *thread_test_pick_next(void);
#endif

#endif /* HOUSTON_THREAD_TEST_H */
