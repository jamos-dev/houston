#ifndef HOUSTON_VMM_TEST_H
#define HOUSTON_VMM_TEST_H

#include <stdbool.h>

/* Run once after PMM and recursive paging initialization, with IRQs disabled. */
bool vmm_run_tests(void);

#endif /* HOUSTON_VMM_TEST_H */
