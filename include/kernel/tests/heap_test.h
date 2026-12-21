#ifndef HOUSTON_HEAP_TEST_H
#define HOUSTON_HEAP_TEST_H

#include <stdbool.h>

/* Run once after heap_init() with IRQs disabled. Halt on failure. */
bool heap_run_tests(void);

#endif
