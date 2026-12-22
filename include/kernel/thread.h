#ifndef HOUSTON_THREAD_H
#define HOUSTON_THREAD_H

#include <stddef.h>
#include <stdint.h>

enum thread_state {
    THREAD_READY,      /* Context is complete and eligible to run. */
    THREAD_RUNNING,    /* Current thread on this CPU. */
    THREAD_BLOCKED,    /* Waiting for an event. */
    THREAD_TERMINATED  /* Cannot resume. Resources await cleanup. */
};

/* The caller keeps the argument valid while the thread uses it. */
typedef void (*thread_entry_t)(void *arg);

struct thread {
    uint32_t id;
    uint32_t *saved_esp; /* Resume frame on the stack. May be stale while running. */
    uint8_t *stack_base; /* Lowest usable address, excluding any guard page. */
    size_t stack_size;   /* Usable bytes. */
    thread_entry_t entry;
    void *arg;
    enum thread_state state;
};

#endif /* HOUSTON_THREAD_H */
