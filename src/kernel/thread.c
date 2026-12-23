#include "kernel/thread.h"
#include "kernel/thread_list.h"
#include "kernel/console/printk.h"
#include "arch/i386/context.h"
#include "arch/i386/cpu.h"
#include "kernel/memory/heap.h"
#ifdef THREAD_TESTS
#include "kernel/tests/thread_test.h"
#endif

#define STACK_BYTES 8192u
#define STACK_ALIGNMENT 16u
/* The heap guarantees 8-byte alignment, so rounding down loses at most 8. */
#define STACK_ALLOCATION (STACK_BYTES + 8u)

struct thread *thread_alloc(void)
{
    struct thread *thread = kmalloc(sizeof(*thread));
    if (!thread) {
        return NULL;
    }

    *thread = (struct thread){ .state = THREAD_NEW };
    thread->stack_base = kmalloc(STACK_ALLOCATION);
    if (!thread->stack_base) {
        kfree(thread);
        return NULL;
    }

    uintptr_t base = (uintptr_t)thread->stack_base;
    uintptr_t top = (base + STACK_ALLOCATION) & ~(uintptr_t)(STACK_ALIGNMENT - 1u);
    thread->stack_size = top - base;
    return thread;
}

void thread_free(struct thread *thread)
{
    if (thread) {
        kfree(thread->stack_base);
        kfree(thread);
    }
}

/* The boot stack belongs to the kernel image, never to the heap. */
static struct thread boot_thread = { .state = THREAD_RUNNING };
static struct thread *current_thread;
static struct thread_list threads;
/* ID 0 belongs to boot and signals exhaustion after unsigned wraparound. */
static uint32_t next_thread_id = 1;

bool thread_init(void)
{
    if (current_thread || !thread_list_append(&threads, &boot_thread)) {
        return false;
    }
    current_thread = &boot_thread;
    return true;
}

struct thread *thread_current(void)
{
    return current_thread;
}

/* The initialized list contains current_thread exactly once. */
static struct thread *scheduler_pick_next(void)
{
    struct thread *candidate = current_thread;
    for (;;) {
        candidate = candidate->next;
        if (!candidate) {
            candidate = threads.head;
        }
        if (candidate == current_thread) {
            return NULL;
        }
        if (candidate->state == THREAD_READY) {
            return candidate;
        }
    }
}

#ifdef THREAD_TESTS
struct thread *thread_test_pick_next(void)
{
    return scheduler_pick_next();
}
#endif

static void thread_trampoline(void)
{
    struct thread *thread = current_thread;
    thread->entry(thread->arg);

    /* Termination and stack reclamation are not implemented yet. */
    cpu_interrupts_disable();
    printk("FATAL: Thread returned unexpectedly\n");
    thread_fallback();
}

static bool thread_make_ready(struct thread *thread)
{
    if (!thread_prepare_context(thread, thread_trampoline, thread_fallback)) {
        return false;
    }

    thread->state = THREAD_READY;
    return thread_list_append(&threads, thread);
}

struct thread *thread_create(thread_entry_t entry, void *arg)
{
    if (!current_thread || !entry || next_thread_id == 0) {
        return NULL;
    }

    struct thread *thread = thread_alloc();
    if (!thread) {
        return NULL;
    }

    thread->id = next_thread_id;
    thread->entry = entry;
    thread->arg = arg;
    if (!thread_make_ready(thread)) {
        thread_free(thread);
        return NULL;
    }

    ++next_thread_id;
    return thread;
}

bool thread_switch_to(struct thread *next)
{
    struct thread *previous = current_thread;
    if (!previous || !next || next == previous || next->state != THREAD_READY ||
        !next->saved_esp) {
        return false;
    }

    previous->state = THREAD_READY;
    next->state = THREAD_RUNNING;
    current_thread = next;
    context_switch(&previous->saved_esp, next->saved_esp);
    return true;
}

void thread_yield(void)
{
    struct thread *next = scheduler_pick_next();
    if (!next) {
        return;
    }

    /* A published READY thread must have a resumable context. */
    if (!thread_switch_to(next)) {
        printk("FATAL: Scheduler switch failed\n");
        cpu_halt();
    }
}
