#ifndef HOUSTON_THREAD_H
#define HOUSTON_THREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCHEDULER_QUANTUM_TICKS 5u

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

/* Single CPU, outside IRQ handlers, IF=DF=0. Initialize Boot and prepare off-list Idle (ID UINT32_MAX) once. */
bool thread_init(void);
/* Borrowed pointer. Do not retain references to workers that may exit
 * and be collected. Copy the ID while the descriptor is still live. */
struct thread *thread_current(void);

/* Create a READY thread without switching. After thread_init(), IF=DF=0,
 * outside IRQ handlers. The caller keeps arg (possibly NULL) alive.
 * The returned pointer is borrowed. Before allocating, a valid request
 * collects terminated workers, invalidating their pointers even if allocation
 * fails. Failure returns NULL without consuming an ID.
 */
struct thread *thread_create(thread_entry_t entry, void *arg);

/* End the current worker, also on return from entry(arg). Ring 0, DF=0,
 * either IF, outside interrupts and guards. Boot and Idle cannot exit.
 * Invalid calls halt. The descriptor and stack survive only until collection. */
void thread_exit(void) __attribute__((noreturn));

/* Switch to a published READY thread with IF=DF=0 outside IRQs and guards. Returns true only on resumption. */
bool thread_switch_to(struct thread *next);

/* Yield to the next READY peer, or return immediately if none exists.
 * Call after thread_init() from a running thread, outside IRQs and guards with DF=0. IF is preserved.
 */
void thread_yield(void);

/* Single CPU. Enable once with IF clear after thread_init(), before first use. */
void scheduler_enable(void);
/* Once per delivered IRQ0 with IF clear. Only requests scheduling. */
void scheduler_tick(void);

/* PIC dispatcher only, IF=0. Exit after EOI with the interrupted EFLAGS. */
void scheduler_irq_enter(void);
void scheduler_irq_exit(uint32_t flags);
void scheduler_request(void); /* Device handler, IF=0. */

/* Thread context only. Balance in reverse order. The outer exit may switch.
 * P allows IRQ delivery. I keeps IF clear until the matching restore.
 */
void preempt_disable(void);
void preempt_enable(void);
uint32_t thread_irq_save(void);
void thread_irq_restore(uint32_t flags);

/* Internal allocation helpers. Call with IRQs disabled outside IRQ handlers.
 * Allocation returns a detached THREAD_NEW descriptor or NULL.
 * Free only unpublished, never-started threads from thread_alloc(), or NULL.
 */
struct thread *thread_alloc(void);
void thread_free(struct thread *thread);

#endif /* HOUSTON_THREAD_H */
