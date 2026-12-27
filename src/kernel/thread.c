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

/* Only detached workers with no live stack users reach this point. */
static void release_thread_storage(struct thread *thread)
{
    kfree(thread->stack_base);
    kfree(thread);
}

void thread_free(struct thread *thread)
{
    if (thread) {
        release_thread_storage(thread);
    }
}

/* The boot stack belongs to the kernel image, never to the heap. */
static struct thread boot_thread = { .state = THREAD_RUNNING };
/* Idle has permanent storage and never joins the ordinary thread list. */
static struct thread idle_thread;
static uint8_t idle_stack[STACK_BYTES] __attribute__((aligned(STACK_ALIGNMENT)));
static struct thread *current_thread;
static struct thread_list threads;
/* Single CPU. Access scheduler state with IF clear. */
static bool scheduler_enabled;
static bool need_reschedule;
static uint32_t ticks_left;
static uint32_t irq_depth;
static uint32_t irq_guard_depth;
static uint32_t preempt_count;
/* Boot owns zero. Stop before assigning the reserved Idle ID. */
static uint32_t next_thread_id = 1;

static void idle_loop(void);
static void thread_reap_terminated(void);

bool thread_init(void)
{
    if (current_thread) {
        return false;
    }

    struct thread idle = {
        .id = UINT32_MAX,
        .state = THREAD_NEW,
        .stack_base = idle_stack,
        .stack_size = sizeof(idle_stack)
    };
    if (!thread_prepare_context(&idle, idle_loop, thread_fallback) ||
        !thread_list_append(&threads, &boot_thread)) {
        return false;
    }
    idle.state = THREAD_READY;
    idle_thread = idle;
    current_thread = &boot_thread;
    return true;
}

struct thread *thread_current(void)
{
    return current_thread;
}

/* Ordinary current belongs to the list. Idle is always off-list.
 * NULL means keep running. A blocking caller is still linked during selection. */
static struct thread *scheduler_pick_next(struct thread *head,
                                          struct thread *current,
                                          struct thread *idle)
{
    /* Search the suffix first. Idle starts directly at the head. */
    if (current != idle) {
        for (struct thread *t = current->next; t; t = t->next) {
            if (t->state == THREAD_READY) {
                return t;
            }
        }
    }

    /* Wrap once for an ordinary thread, or scan to NULL from Idle. */
    for (struct thread *t = head; t && t != current; t = t->next) {
        if (t->state == THREAD_READY) {
            return t;
        }
    }
    return current != idle && current->state == THREAD_BLOCKED ? idle : NULL;
}

#ifdef THREAD_TESTS
bool thread_test_idle_context(void)
{
    const uint32_t *frame = idle_thread.saved_esp;
    uintptr_t top = (uintptr_t)idle_stack + sizeof(idle_stack);
    return idle_thread.id == UINT32_MAX && idle_thread.state == THREAD_READY &&
           !idle_thread.next && !idle_thread.entry && !idle_thread.arg &&
           idle_thread.stack_base == idle_stack && idle_thread.stack_size == 8192u &&
           !(top % 16u) && (uintptr_t)frame == top - 24u &&
           !frame[0] && !frame[1] && !frame[2] && !frame[3] &&
           frame[4] == (uintptr_t)idle_loop && frame[5] == (uintptr_t)thread_fallback;
}

struct thread *thread_test_pick_next(void)
{
    return scheduler_pick_next(threads.head, current_thread, &idle_thread);
}

struct thread *thread_test_select(struct thread *head, struct thread *current,
                                  struct thread *idle)
{
    return scheduler_pick_next(head, current, idle);
}
#endif

static void thread_trampoline(void)
{
    struct thread *thread = current_thread;
    if (scheduler_enabled) {
        cpu_interrupts_enable();
    }
    thread->entry(thread->arg);
    thread_exit();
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
    if (!current_thread || !entry || next_thread_id == UINT32_MAX) {
        return NULL;
    }

    thread_reap_terminated();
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

/* One CPU runs one thread. Reset before switching stacks, never on return. */
static void start_quantum(void)
{
    need_reschedule = false;
    ticks_left = SCHEDULER_QUANTUM_TICKS;
}

/* IF=DF=0. Validate the entire handoff before committing either state.
 * A terminated caller must never resume on its saved stack. */
static bool switch_to(struct thread *next, enum thread_state outgoing)
{
    struct thread *previous = current_thread;
    if (irq_depth || irq_guard_depth || preempt_count ||
        !previous || previous->state != THREAD_RUNNING ||
        (outgoing != THREAD_READY && outgoing != THREAD_BLOCKED &&
         outgoing != THREAD_TERMINATED) ||
        (previous == &idle_thread && outgoing != THREAD_READY) ||
        (previous == &boot_thread && outgoing == THREAD_TERMINATED) ||
        (next == &idle_thread && (outgoing == THREAD_READY || !scheduler_enabled)) ||
        !next || next == previous ||
        next->state != THREAD_READY || !next->saved_esp) {
        return false;
    }

    start_quantum();
    previous->state = outgoing;
    next->state = THREAD_RUNNING;
    current_thread = next;
    context_switch(&previous->saved_esp, next->saved_esp);
    if (outgoing == THREAD_TERMINATED) {
        thread_fallback();
    }
    return true;
}

bool thread_switch_to(struct thread *next)
{
    return switch_to(next, THREAD_READY);
}

/* IF=DF=0. Keep the current worker linked and running during selection.
 * Only rejection returns. switch_to validates the transition before commit. */
static bool terminate_current(void)
{
    if (!current_thread || irq_depth || irq_guard_depth || preempt_count) {
        return false;
    }
    struct thread *next = scheduler_pick_next(threads.head, current_thread, &idle_thread);
    return switch_to(next ? next : &idle_thread, THREAD_TERMINATED);
}

#ifdef THREAD_TESTS
bool thread_test_terminate(void)
{
    return terminate_current();
}

/* Only the IRQ0 test arranges a wake source and permits Idle.
 * Select while the caller is still RUNNING so failure needs no rollback. */
bool thread_test_block(bool allow_idle)
{
    uint32_t flags = cpu_interrupts_save();
    bool resumed = false;
    if (current_thread && current_thread != &idle_thread &&
        !irq_depth && !irq_guard_depth && !preempt_count) {
        struct thread *next = scheduler_pick_next(threads.head, current_thread, &idle_thread);
        if (!next && allow_idle) {
            next = &idle_thread;
        }
        resumed = switch_to(next, THREAD_BLOCKED);
    }
    cpu_interrupts_restore(flags);
    return resumed;
}
#endif

static void __attribute__((noreturn)) scheduler_error(void)
{
    printk("FATAL: Invalid scheduler transition\n");
    thread_fallback();
}

/* The caller runs on its own stack outside IRQs. */
static void thread_reap_terminated(void)
{
    if ((cpu_interrupts_save() & EFLAGS_IF) || irq_depth ||
        !current_thread || current_thread->state != THREAD_RUNNING) {
        scheduler_error();
    }

    struct thread *t = threads.head;
    while (t) {
        /* Removal clears next. Neither allocation is accessible after release. */
        struct thread *next = t->next;
        if (t->state == THREAD_TERMINATED) {
            if (t == current_thread || t == &boot_thread || t == &idle_thread ||
                !t->stack_base || !thread_list_remove(&threads, t)) {
                scheduler_error();
            }
            release_thread_storage(t);
        }
        t = next;
    }
}

#ifdef THREAD_TESTS
void thread_test_reap(void)
{
    thread_reap_terminated();
}
#endif

void thread_exit(void)
{
    cpu_interrupts_disable();
    terminate_current();
    scheduler_error();
}

static void idle_loop(void)
{
    for (;;) {
        /* Keep IF clear from the scan through the call to STI / HLT. */
        cpu_interrupts_disable();
        thread_reap_terminated();
        struct thread *next = scheduler_pick_next(threads.head, current_thread, &idle_thread);
        if (!next) {
#ifdef THREAD_TESTS
            thread_test_before_halt();
#endif
            cpu_enable_and_halt();
        } else if (!thread_switch_to(next)) {
            scheduler_error();
        }
    }
}

void scheduler_enable(void)
{
    if (!current_thread || scheduler_enabled || irq_depth) {
        scheduler_error();
    }
    start_quantum();
    scheduler_enabled = true;
}

void scheduler_tick(void)
{
    /* Stay at zero while a guard delays the scheduling decision. */
    if (!scheduler_enabled || current_thread == &idle_thread || !ticks_left) {
        return;
    }
    --ticks_left;
    if (!ticks_left) {
        scheduler_request();
    }
}

/* IF stays clear through selection and the handoff to another stack. */
static void schedule(void)
{
    struct thread *next = scheduler_pick_next(threads.head, current_thread, &idle_thread);
    if (!next) {
        start_quantum();
        return;
    }
    if (!thread_switch_to(next)) {
        scheduler_error();
    }
}

void thread_yield(void)
{
    uint32_t flags = cpu_interrupts_save();
    if (!current_thread || irq_depth || irq_guard_depth || preempt_count) {
        scheduler_error();
    }
    schedule();
    cpu_interrupts_restore(flags);
}

void scheduler_request(void)
{
    need_reschedule = true;
}

static void reschedule_if_pending(uint32_t flags)
{
    if (need_reschedule && scheduler_enabled && current_thread &&
        current_thread->state == THREAD_RUNNING && (flags & EFLAGS_IF) &&
        !irq_depth && !irq_guard_depth && !preempt_count) {
        schedule();
    }
}

void scheduler_irq_enter(void)
{
    if (irq_depth == UINT32_MAX) {
        scheduler_error();
    }
    ++irq_depth;
}

void scheduler_irq_exit(uint32_t flags)
{
    if (!irq_depth) {
        scheduler_error();
    }
    --irq_depth;
    reschedule_if_pending(flags);
}

static uint32_t guard_enter(uint32_t *depth)
{
    uint32_t flags = cpu_interrupts_save();
    if (irq_depth || *depth == UINT32_MAX) {
        scheduler_error();
    }
    ++*depth;
    return flags;
}

static void guard_leave(uint32_t *depth, uint32_t flags)
{
    if (irq_depth || !*depth) {
        scheduler_error();
    }
    --*depth;
    reschedule_if_pending(flags);
    cpu_interrupts_restore(flags);
}

void preempt_disable(void)
{
    uint32_t flags = guard_enter(&preempt_count);
    cpu_interrupts_restore(flags);
}

void preempt_enable(void)
{
    uint32_t flags = cpu_interrupts_save();
    guard_leave(&preempt_count, flags);
}

uint32_t thread_irq_save(void)
{
    return guard_enter(&irq_guard_depth);
}

void thread_irq_restore(uint32_t flags)
{
    guard_leave(&irq_guard_depth, flags);
}
