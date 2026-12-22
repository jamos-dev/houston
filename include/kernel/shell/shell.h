#ifndef HOUSTON_SHELL_H
#define HOUSTON_SHELL_H

/* Initialize the command line as an empty C string. */
void shell_init(void);

/* Run after keyboard and shell initialization. Enables IRQs, never returns. */
void shell_run(void);

#endif
