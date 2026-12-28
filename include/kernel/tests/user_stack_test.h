#ifndef HOUSTON_USER_STACK_TEST_H
#define HOUSTON_USER_STACK_TEST_H

#include <stdbool.h>

/* Run after heap setup with IRQs disabled. Leaves the initial stack ready. */
bool user_stack_run_tests(void);

#endif /* HOUSTON_USER_STACK_TEST_H */
