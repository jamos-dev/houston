#ifndef HOUSTON_THREAD_H
#define HOUSTON_THREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum thread_state {
    THREAD_READY,      /* Context is complete and eligible to run. */
    THREAD_RUNNING,    /* Current thread on this CPU. */
    THREAD_BLOCKED,    /* Waiting for an event. */
    THREAD_TERMINATED, /* Cannot resume. Resources await cleanup. */
    THREAD_NEW         /* Allocated without a resume frame. */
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
    struct thread *next; /* NULL when detached or last in the list. */
};

/* Single CPU, outside IRQ handlers, IF=DF=0. Initialize once on the boot stack. */
bool thread_init(void);
struct thread *thread_current(void);

/* Create a READY thread without switching. Call after thread_init() with IF=0
 * outside IRQ handlers. The caller keeps arg (possibly NULL) alive. The kernel
 * owns the returned descriptor and stack. Failure returns NULL without using an ID.
 */
struct thread *thread_create(thread_entry_t entry, void *arg);

/* Switch to a published READY thread. Returns true only on resumption. */
bool thread_switch_to(struct thread *next);

/* Yield to the next READY peer, or return immediately if none exists.
 * Call after thread_init() from a running thread, outside IRQs with IF=DF=0.
 */
void thread_yield(void);

/* Internal allocation helpers. Call with IRQs disabled outside IRQ handlers.
 * Allocation returns a detached THREAD_NEW descriptor or NULL.
 * Free only unpublished, never-started threads from thread_alloc(), or NULL.
 */
struct thread *thread_alloc(void);
void thread_free(struct thread *thread);

#endif /* HOUSTON_THREAD_H */
