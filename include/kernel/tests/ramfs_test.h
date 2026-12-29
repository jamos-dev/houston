#ifndef HOUSTON_RAMFS_TEST_H
#define HOUSTON_RAMFS_TEST_H

/* Run once before ramfs_init() with IRQs disabled. The caller halts afterwards. */
void ramfs_run_tests(void);

#endif
