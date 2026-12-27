#include "kernel/tests/thread_test.h"
#include "kernel/thread.h"
#include "arch/i386/context.h"
#include "arch/i386/cpu.h"
#include "arch/i386/pic.h"
#include "arch/i386/io.h"
#include "arch/i386/pit.h"
#include "kernel/console/printk.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        cpu_interrupts_disable(); \
        printk("[thread] FAIL at line %u\n", (unsigned)__LINE__); \
        thread_fallback(); \
    } \
} while (0)

/* Address markers only. These functions are never entered. */
static void test_trampoline(void) {}
static void test_fallback(void) {}

static bool same_heap(const heap_stats_t *before)
{
    heap_stats_t now;
    return heap_get_stats(&now) &&
           now.total_bytes == before->total_bytes &&
           now.used_bytes == before->used_bytes &&
           now.free_bytes == before->free_bytes &&
           now.metadata_bytes == before->metadata_bytes &&
           now.block_count == before->block_count &&
           now.free_block_count == before->free_block_count;
}

/* All three suspended workers retain their arguments across series. */
#define WORKERS 3u
#define YIELD_ROUNDS 2u
static struct thread *boot;
static struct thread *workers[WORKERS];
static uint32_t patterns[WORKERS] = { 0xaaaaaaaa, 0xbbbbbbbb, 0xcccccccc };
static unsigned visits;
static unsigned target;
static unsigned totals[WORKERS];

/* Boot changes only suspended workers. Bits 0, 1 and 2 represent A, B and C. */
static const struct {
    unsigned blocked;
    const char *order;
} cases[] = {
    { 0, "ABC" }, { 2, "AC" }, { 1, "BC" }, { 4, "AB" },
    { 3, "C" }, { 5, "B" }, { 6, "A" }, { 7, "" }, { 0, "ABC" }
};
static unsigned blocked;
static bool record_visits;
static unsigned runs[WORKERS];
static char trace[WORKERS + 1];
/* Keep full stack copies off the 16 KiB boot stack. */
static uint8_t snapshots[WORKERS][8200];
extern char _boot_stack_pointer;

static bool valid_contexts(struct thread *running)
{
    if (thread_current() != running || boot->next != workers[0] ||
        boot->state != (running == boot ? THREAD_RUNNING : THREAD_READY)) {
        return false;
    }

    /* The linker reserves 16 KiB. Four registers and EIP occupy 20 bytes. */
    uintptr_t top = (uintptr_t)&_boot_stack_pointer;
    uintptr_t esp = (uintptr_t)boot->saved_esp;
    if (running != boot && (esp < top - 16384 || esp > top - 20)) {
        return false;
    }

    for (unsigned i = 0; i < WORKERS; ++i) {
        struct thread *t = workers[i];
        struct thread *next = i + 1 < WORKERS ? workers[i + 1] : NULL;
        enum thread_state expected = running == t ? THREAD_RUNNING : THREAD_READY;
        if (blocked & (1u << i)) {
            expected = THREAD_BLOCKED;
        }
        if (t->id != i + 1 || t->next != next || t->state != expected ||
            *(volatile uint32_t *)t->stack_base != patterns[i]) {
            return false;
        }
        uintptr_t base = (uintptr_t)t->stack_base;
        esp = (uintptr_t)t->saved_esp;
        if (running != t && (esp < base + 4 || esp > base + t->stack_size - 20)) {
            return false;
        }
    }
    return true;
}

/* Snapshot descriptors in list order, including the running thread. */
static bool selection_matches(struct thread *expected)
{
    struct thread *running = thread_current();
    struct thread saved[WORKERS + 1];
    unsigned count = 0;
    for (struct thread *t = boot; t; t = t->next) {
        if (count == WORKERS + 1) {
            return false;
        }
        saved[count++] = *t;
    }

    if (thread_test_pick_next() != expected || thread_test_pick_next() != expected ||
        thread_current() != running) {
        return false;
    }
    struct thread *t = boot;
    for (unsigned i = 0; i < count; ++i) {
        if (!t || t->state != saved[i].state || t->saved_esp != saved[i].saved_esp ||
            t->next != saved[i].next) {
            return false;
        }
        t = t->next;
    }
    return !t;
}

/* Model blocking and wakeups without touching the live Boot or Idle state. */
static bool idle_selection_matches(void)
{
    struct thread idle = { .id = UINT32_MAX, .state = THREAD_RUNNING };
    struct thread a = { .id = 1 };
    struct thread b = { .id = 2 };
    struct thread c = { .id = 3 };
    a.next = &b;
    b.next = &c;

    if (thread_test_select(NULL, &idle, &idle)) {
        return false;
    }

    /* Each bit makes one ordinary thread ready. Expected order is A, B, C. */
    for (unsigned mask = 0; mask < 8; ++mask) {
        a.state = mask & 1 ? THREAD_READY : THREAD_BLOCKED;
        b.state = mask & 2 ? THREAD_READY : THREAD_BLOCKED;
        c.state = mask & 4 ? THREAD_READY : THREAD_BLOCKED;
        struct thread *first = mask & 1 ? &a : mask & 2 ? &b : mask & 4 ? &c : NULL;
        if (thread_test_select(&a, &idle, &idle) != first) {
            return false;
        }
    }

    /* B would block. A is reachable only by wrapping past C. */
    idle.state = THREAD_READY;
    b.state = THREAD_BLOCKED;
    if (thread_test_select(&a, &b, &idle) != &c) {
        return false;
    }
    c.state = THREAD_BLOCKED;
    if (thread_test_select(&a, &b, &idle) != &a) {
        return false;
    }
    a.state = THREAD_BLOCKED;
    if (thread_test_select(&a, &b, &idle) != &idle || b.state != THREAD_BLOCKED) {
        return false;
    }
    b.state = THREAD_RUNNING;
    return !thread_test_select(&a, &b, &idle) && a.next == &b && b.next == &c &&
           !c.next && !idle.next && idle.state == THREAD_READY;
}

static bool terminating;
static unsigned exit_order;
static volatile bool irq_rejected;
static volatile bool idle_rejected;

static void try_irq_termination(void)
{
    pic_mask_irq(0);
    timer_handler();
    irq_rejected = !thread_test_terminate();
}

static void test_worker(void *arg)
{
    unsigned i = thread_current()->id - 1;
    CHECK(i < WORKERS && arg == (i == 1 ? NULL : &patterns[i]));
    struct thread *self = workers[i];
    /* C is the tail, so its first candidate must be Boot. */
    CHECK(selection_matches(i + 1 < WORKERS ? workers[i + 1] : boot));
    volatile uint32_t marker = patterns[i];
    volatile uint32_t data[8];
    volatile unsigned count = 0;
    CHECK((uintptr_t)data >= (uintptr_t)self->stack_base);
    CHECK((uintptr_t)data + sizeof(data) <= (uintptr_t)self->stack_base + self->stack_size);
    for (unsigned j = 0; j < 8; ++j) {
        data[j] = patterns[i] ^ j;
    }

    /* Each worker yields without naming its successor. */
    for (unsigned round = 0; round < YIELD_ROUNDS; ++round) {
        CHECK(valid_contexts(self) && visits == round * WORKERS + i);
        ++visits;
        thread_yield();
        CHECK(valid_contexts(self) && marker == patterns[i]);
        for (unsigned j = 0; j < 8; ++j) {
            CHECK(data[j] == (patterns[i] ^ j));
        }
    }

    volatile unsigned local_runs = 0;
    while (record_visits) {
        CHECK(!(blocked & (1u << i)) && valid_contexts(self));
        CHECK(visits < WORKERS && local_runs == runs[i]);
        trace[visits++] = 'A' + i;
        ++local_runs;
        ++runs[i];
        CHECK(thread_test_yield(patterns[i]));
        CHECK(local_runs == runs[i] && marker == patterns[i]);
        for (unsigned j = 0; j < 8; ++j) {
            CHECK(data[j] == (patterns[i] ^ j));
        }
    }

    /* Finish the last probe on every stack before the manual tests. */
    thread_yield();

    for (;;) {
        CHECK(valid_contexts(self) && visits % WORKERS == i);
        CHECK(marker == patterns[i] && count == totals[i]);
        for (unsigned j = 0; j < 8; ++j) {
            CHECK(data[j] == (patterns[i] ^ j));
        }
        ++count;
        ++totals[i];
        ++visits;
        /* The last transfer in each series returns C to the boot stack. */
        struct thread *next = visits == target - 1 ? boot : workers[(i + 1) % WORKERS];
        CHECK(thread_switch_to(next));
        if (terminating) {
            CHECK(thread_current() == self && self->state == THREAD_RUNNING);
            CHECK(i == exit_order && marker == patterns[i]);
            if (i == 0) {
                uint32_t *saved = self->saved_esp;
                uint32_t *other = workers[1]->saved_esp;
                pic_register_handler(0, try_irq_termination);
                pic_unmask_irq(0);
                CHECK(thread_test_irq() && irq_rejected);
                pic_register_handler(0, timer_handler);
                preempt_disable();
                CHECK(!thread_test_terminate());
                preempt_enable();
                uint32_t flags = thread_irq_save();
                CHECK(!thread_test_terminate());
                thread_irq_restore(flags);
                CHECK(thread_current() == self && self->state == THREAD_RUNNING);
                CHECK(workers[1]->state == THREAD_READY);
                CHECK(self->saved_esp == saved && workers[1]->saved_esp == other);
            }
            ++exit_order;
            if (i == 1) {
                thread_exit();
            }
            if (i == 0) {
                cpu_interrupts_enable();
            }
            return; /* A returns with IF=1, C with IF=0 and a wake IRQ armed. */
        }
    }
}

/* Mask after each delivery so the test controls every scheduling request. */
static volatile unsigned deliveries;
static volatile unsigned stage;
static bool boot_woken;

static void request_irq(void)
{
    pic_mask_irq(0);
    ++deliveries;
    scheduler_request();
    scheduler_request();
}

/* Deliver exactly one real PIT tick per probe, including across a switch. */
static void single_tick_irq(void)
{
    pic_mask_irq(0);
    timer_handler();
}

static bool run_tick(void)
{
    uint32_t before = pit_get_ticks();
    pic_unmask_irq(0);
    return thread_test_irq() && pit_get_ticks() - before == 1;
}

static void irq_worker(void *arg)
{
    (void)arg;
    volatile uint32_t marker = 0x13572468;
    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    CHECK(deliveries == 1);
    stage = 1;
    pic_unmask_irq(0);
    CHECK(thread_test_irq());
    cpu_interrupts_enable();
    for (;;) {
        CHECK(marker == 0x13572468);
        ++stage;
        if (boot->state == THREAD_BLOCKED) {
            /* All other workers are blocked. A yield must keep us running. */
            struct thread *self = thread_current();
            uint32_t *saved = boot->saved_esp;
            CHECK(saved && !thread_test_pick_next() && !boot_woken);
            thread_yield();
            CHECK(thread_current() == self && self->state == THREAD_RUNNING);
            CHECK(marker == 0x13572468 && (cpu_interrupts_save() & EFLAGS_IF));
            CHECK(boot->state == THREAD_BLOCKED && boot->saved_esp == saved);
            CHECK(!thread_switch_to(boot));
            boot->state = THREAD_READY;
            CHECK(thread_test_pick_next() == boot);
            boot_woken = true;
            cpu_interrupts_enable();
        }
        thread_yield();
        CHECK(cpu_interrupts_save() & EFLAGS_IF);
        cpu_interrupts_enable();
    }
}

/* Observe the outgoing thread before the PIC dispatcher sends EOI.
 * No logging, thread selection or manual requests in this handler. */
#define SPIN_ROUNDS 1000u
#define GUARDED_ROUNDS 16u
#define SPIN_TICKS (SPIN_ROUNDS * (WORKERS + 1) * SCHEDULER_QUANTUM_TICKS)
static uint32_t progress[WORKERS];
static struct thread *spinners[WORKERS];
static uint32_t last_progress[WORKERS];
static unsigned completed[WORKERS];
static unsigned first_bad_tick;
static volatile unsigned observed;

static void observe_tick(void)
{
    unsigned tick = observed;
    timer_handler();
    if (tick >= SPIN_TICKS) {
        return;
    }
    unsigned slice = tick / SCHEDULER_QUANTUM_TICKS;
    unsigned slot = slice % (WORKERS + 1);
    struct thread *expected = slot ? spinners[slot - 1] : boot;
    if (thread_current() != expected && !first_bad_tick) {
        first_bad_tick = tick + 1;
    }
    if (slot && (tick + 1) % SCHEDULER_QUANTUM_TICKS == 0) {
        unsigned i = slot - 1;
        uint32_t now = progress[i];
        /* Unsigned subtraction also covers a counter wrap between samples.
         * A failed ASM probe stops at zero and cannot make further progress. */
        if (now && now - last_progress[i] != 0) {
            ++completed[i];
        }
        last_progress[i] = now;
    }
    observed = tick + 1;
    if (observed == SPIN_TICKS) {
        pic_mask_irq(0);
    }
}

#define IDLE_ROUNDS 1000u
static struct thread *volatile observed_idle;
static volatile unsigned idle_ticks;
static volatile unsigned wake_tick;
static volatile bool pending_seen;

void thread_test_before_halt(void)
{
    if (terminating && !idle_rejected) {
        /* Supply a valid target with IF clear to isolate the Idle rejection. */
        CHECK(boot->state == THREAD_BLOCKED);
        boot->state = THREAD_READY;
        idle_rejected = !thread_test_terminate();
        CHECK(thread_current() == observed_idle && boot->state == THREAD_READY);
        boot->state = THREAD_BLOCKED;
    }
    if (wake_tick != 1) {
        return;
    }

    /* OCW3 selects the master PIC request register. Bit 0 is IRQ0.
     * IF stays clear. Only the external test timeout can stop a dead PIT. */
    const uint8_t read_irr = 0x0a;
    outb(PIC1_PORT, read_irr);
    while (!(inb(PIC1_PORT) & 1u)) {
    }
    /* During reclamation stress, keep IRQ0 masked across the old IRET.
     * Deliver the latched request only after this iteration reached Idle. */
    pic_unmask_irq(0);
    pending_seen = true;
}

static void wake_boot(void)
{
    timer_handler();
    struct thread *idle = thread_current();
    CHECK(idle->id == UINT32_MAX && idle->state == THREAD_RUNNING);
    CHECK(boot->state == THREAD_BLOCKED);
    observed_idle = idle;
    if (++idle_ticks == wake_tick) {
        boot->state = THREAD_READY;
        scheduler_request();
    }
}

static volatile bool reverse_wakeup;
static volatile bool pair_failed;
static volatile unsigned pair_rounds;
static volatile unsigned pair_completed[2];

/* Tick zero wakes both workers. Sample each outgoing quantum before EOI.
 * Boot becomes eligible only on B's last tick, without a forced switch. */
static void wake_pair(void)
{
    timer_handler();
    unsigned tick = idle_ticks++;
    struct thread *current = thread_current();
    if (boot->state != THREAD_BLOCKED || current->state != THREAD_RUNNING) {
        pair_failed = true;
    }
    if (!tick) {
        if (current->id != UINT32_MAX || spinners[0]->state != THREAD_BLOCKED ||
            spinners[1]->state != THREAD_BLOCKED) {
            pair_failed = true;
        }
        /* Keep the two publication orders observable even with optimization. */
        unsigned first = reverse_wakeup ? 1 : 0;
        volatile struct thread *a = spinners[first];
        volatile struct thread *b = spinners[1 - first];
        a->state = THREAD_READY;
        b->state = THREAD_READY;
        scheduler_request();
        return;
    }

    /* Worker ticks start at one, immediately after the Idle wakeup. */
    unsigned slot = ((tick - 1) / SCHEDULER_QUANTUM_TICKS) % 2;
    if (current != spinners[slot] || spinners[1 - slot]->state != THREAD_READY) {
        pair_failed = true;
    }
    if (tick % SCHEDULER_QUANTUM_TICKS == 0) {
        uint32_t now = progress[slot];
        if (!now || now == last_progress[slot]) {
            pair_failed = true;
        }
        last_progress[slot] = now;
        ++pair_completed[slot];
    }
    if (tick == 2 * pair_rounds * SCHEDULER_QUANTUM_TICKS) {
        pic_mask_irq(0);
        boot->state = THREAD_READY;
    }
}

/* Select at thread_run_tests entry in a fresh VM with an empty heap. */
#define EXIT_ROUNDS 1000u
#define LIVE_LIMIT 7u /* Seven 8248-byte pairs fit in 64 KiB. */
static volatile bool exit_stress;
static unsigned finished;

static void exit_worker(void *arg)
{
    (void)arg;
    struct thread *self = thread_current();
    volatile uint32_t marker = self->id;
    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    CHECK(self->id == finished + 1);

    /* Worker 1 is preempted on expiry. Worker 2 keeps the request pending
     * by leaving its guard with IF clear, then exits with no guard held. */
    if (self->id <= 2) {
        if (self->id == 2) {
            preempt_disable();
        }
        for (unsigned i = 0; i < SCHEDULER_QUANTUM_TICKS; ++i) {
            CHECK(run_tick());
        }
        if (self->id == 2) {
            preempt_enable();
        }
    }
    CHECK(thread_current() == self && marker == self->id);
    ++finished;
    if (self->id % 2 == 0) {
        thread_exit();
    }
    /* Odd workers return through the trampoline. */
}

/* Completion evidence lives outside the stack that Idle will release. */
static unsigned last_exit_id;

static void last_worker(void *arg)
{
    (void)arg;
    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    CHECK(boot->state == THREAD_BLOCKED);
    last_exit_id = thread_current()->id;
    /* Return through the trampoline. Only Idle can run next. */
}

static void test_exit_stress(void)
{
    struct thread *live[LIVE_LIMIT];
    heap_stats_t stats, empty;
    volatile uint32_t marker = 0xabcdef01;
    uint32_t used = pmm_get_used_frames();
    uint32_t free_frames = pmm_get_free_frames();
    boot = thread_current();
    CHECK(boot && !boot->next && heap_get_stats(&stats));
    CHECK(stats.free_bytes == 65528);
    empty = stats;
    thread_test_reap();
    CHECK(same_heap(&empty) && !boot->next);
    scheduler_enable();
    pic_register_handler(0, single_tick_irq);

    for (unsigned i = 0; i < EXIT_ROUNDS; ++i) {
        uint32_t start = pit_get_ticks();
        struct thread *t = thread_create(exit_worker, NULL);
        CHECK(t && t->id == i + 1 && !t->next);
        CHECK(boot->next == t && t->state == THREAD_READY);
        *(volatile uint32_t *)t->stack_base = t->id;
        CHECK(heap_get_stats(&stats));
        CHECK(stats.free_bytes == empty.free_bytes - 8248);
        CHECK(thread_switch_to(t));
        if (i == 0) {
            CHECK(!finished && t->state == THREAD_READY);
            CHECK(pit_get_ticks() - start == SCHEDULER_QUANTUM_TICKS);
            CHECK(thread_switch_to(t)); /* Finish the suspended IRQ return. */
        }
        CHECK(finished == i + 1 && t->state == THREAD_TERMINATED);
        CHECK(pit_get_ticks() - start == (i < 2 ? SCHEDULER_QUANTUM_TICKS : 0));
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(marker == 0xabcdef01 && !(cpu_interrupts_save() & EFLAGS_IF));
        CHECK(*(volatile uint32_t *)t->stack_base == t->id);
        CHECK(!thread_switch_to(t) && same_heap(&stats));
        /* The next valid creation may reuse this address. */
    }
    pic_register_handler(0, timer_handler);
    CHECK(thread_test_idle_context() && !thread_test_pick_next());
    CHECK(!thread_create(NULL, NULL) && same_heap(&stats));
    CHECK(boot->next && boot->next->state == THREAD_TERMINATED);
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[thread] Automatic reclaim x %u without Idle: PASS\n", finished);

    /* Fill the heap with live workers. Creation must preserve every one. */
    for (unsigned i = 0; i < LIVE_LIMIT; ++i) {
        live[i] = thread_create(exit_worker, NULL);
        CHECK(live[i] && live[i]->id == EXIT_ROUNDS + i + 1 && !live[i]->next);
    }
    CHECK(heap_get_stats(&stats) && stats.free_bytes == 7792);
    CHECK(!thread_create(exit_worker, NULL) && same_heap(&stats));
    CHECK(boot->next == live[0]);
    for (unsigned i = 0; i < LIVE_LIMIT; ++i) {
        CHECK(live[i]->state == THREAD_READY && live[i]->saved_esp);
        CHECK(live[i]->next == (i + 1 < LIVE_LIMIT ? live[i + 1] : NULL));
    }

    /* Each exit hands off to the next worker, then the tail returns to Boot. */
    CHECK(thread_switch_to(live[0]));
    CHECK(finished == EXIT_ROUNDS + LIVE_LIMIT && thread_current() == boot);
    CHECK(!thread_test_pick_next() && same_heap(&stats));
    for (unsigned i = 0; i < LIVE_LIMIT; ++i) {
        CHECK(live[i]->state == THREAD_TERMINATED);
        live[i] = NULL;
    }

    /* Retry without an explicit drain. The failed attempt consumed no ID. */
    struct thread *retry = thread_create(exit_worker, NULL);
    CHECK(retry && boot->next == retry && !retry->next);
    CHECK(retry->id == EXIT_ROUNDS + LIVE_LIMIT + 1);
    CHECK(heap_get_stats(&stats) && stats.free_bytes == empty.free_bytes - 8248);
    CHECK(thread_switch_to(retry));
    CHECK(finished == EXIT_ROUNDS + LIVE_LIMIT + 1 && retry->state == THREAD_TERMINATED);
    retry = NULL;
    thread_test_reap();
    CHECK(!boot->next && same_heap(&empty) && thread_test_idle_context());
    thread_test_reap();
    CHECK(!boot->next && same_heap(&empty));
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(marker == 0xabcdef01 && !(cpu_interrupts_save() & EFLAGS_IF));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[thread] Live limit, rollback, automatic retry and final drain: PASS\n");

    /* Check the heap before another create can hide a missed Idle collection. */
    pic_register_handler(0, wake_boot);
    wake_tick = 1;
    uint32_t start = pit_get_ticks();
    for (unsigned i = 0; i < IDLE_ROUNDS; ++i) {
        idle_ticks = 0;
        pending_seen = false;
        CHECK(thread_create(last_worker, NULL));
        CHECK(thread_test_idle_round(marker + i));
        pic_mask_irq(0);
        CHECK(last_exit_id == finished + i + 1);
        CHECK(pending_seen && idle_ticks == 1);
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(!boot->next && marker == 0xabcdef01 && same_heap(&empty));
        CHECK(observed_idle && observed_idle->state == THREAD_READY);
    }
    pic_register_handler(0, timer_handler);
    CHECK(pit_get_ticks() - start == IDLE_ROUNDS);
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[thread] Idle reclaimed last worker x %u with pending IRQ0: PASS\n",
           IDLE_ROUNDS);
}

/* Two workers run two full rounds before either can finish. */
#define LIFECYCLE_TICKS (4u * SCHEDULER_QUANTUM_TICKS)
static volatile bool lifecycle_stress;
static volatile unsigned lifecycle_ticks;
static volatile unsigned lifecycle_finished;
static volatile unsigned lifecycle_progress[2];

static void lifecycle_irq(void)
{
    unsigned tick = lifecycle_ticks;
    if (tick == LIFECYCLE_TICKS) {
        /* Only Idle unmasks IRQ0 again, after reclaiming both workers. */
        CHECK(pending_seen && !boot->next);
        wake_boot();
        return;
    }

    timer_handler();
    unsigned slot = (tick / SCHEDULER_QUANTUM_TICKS) % 2;
    CHECK(boot->state == THREAD_BLOCKED);
    CHECK(thread_current()->id == lifecycle_finished + slot + 1);
    if ((tick + 1) % SCHEDULER_QUANTUM_TICKS == 0) {
        CHECK(lifecycle_progress[slot] != last_progress[slot]);
        last_progress[slot] = lifecycle_progress[slot];
    }
    lifecycle_ticks = tick + 1;
    if (lifecycle_ticks == LIFECYCLE_TICKS) {
        pic_mask_irq(0);
    }
}

static void lifecycle_worker(void *arg)
{
    unsigned slot = *(unsigned *)arg;
    struct thread *self = thread_current();
    volatile uint32_t marker = self->id;
    while (lifecycle_ticks < LIFECYCLE_TICKS) {
        ++lifecycle_progress[slot];
    }

    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    CHECK(thread_current() == self && marker == self->id);
    CHECK(*(volatile uint32_t *)self->stack_base == marker);
    CHECK(boot->state == THREAD_BLOCKED && marker == lifecycle_finished + 1);
    ++lifecycle_finished;
    if (slot == 1) {
        thread_exit();
    }
    /* A returns through the trampoline. B resumes its suspended IRQ. */
}

static void test_lifecycle_stress(void)
{
    heap_stats_t empty;
    unsigned slots[] = { 0, 1 };
    uint32_t used = pmm_get_used_frames();
    uint32_t free_frames = pmm_get_free_frames();
    boot = thread_current();
    CHECK(boot && !boot->next && heap_get_stats(&empty));
    CHECK(empty.free_bytes == 65528 && empty.block_count == 1);
    scheduler_enable();
    pic_register_handler(0, lifecycle_irq);
    wake_tick = 1;

    for (unsigned round = 0; round < EXIT_ROUNDS; ++round) {
        lifecycle_ticks = 0;
        idle_ticks = 0;
        pending_seen = false;
        for (unsigned i = 0; i < 2; ++i) {
            last_progress[i] = lifecycle_progress[i];
            struct thread *t = thread_create(lifecycle_worker, &slots[i]);
            CHECK(t && t->id == lifecycle_finished + i + 1);
            *(volatile uint32_t *)t->stack_base = t->id;
        }
        uint32_t start = pit_get_ticks();
        pic_unmask_irq(0);
        CHECK(thread_test_block(false));
        pic_mask_irq(0);
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(!boot->next && lifecycle_finished == 2 * (round + 1));
        CHECK(lifecycle_ticks == LIFECYCLE_TICKS && pending_seen && idle_ticks == 1);
        CHECK(pit_get_ticks() - start == LIFECYCLE_TICKS + 1);
        CHECK(same_heap(&empty));
        CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    }
    pic_register_handler(0, timer_handler);
    printk("[thread] Lifecycle stress: %u rounds, %u workers: PASS\n",
           EXIT_ROUNDS, lifecycle_finished);
    printk("[thread] Lifecycle heap and PMM stable: PASS\n");
}

void thread_run_tests(void)
{
    if (lifecycle_stress) {
        test_lifecycle_stress();
        return;
    }
    if (exit_stress) {
        test_exit_stress();
        return;
    }

    heap_stats_t empty, before;
    struct thread *threads[7]; /* Seven 8248-byte pairs fit in 64 KiB. */

    CHECK(sizeof(struct thread) == 32);
    CHECK(heap_get_stats(&empty));
    CHECK(empty.total_bytes == 65536 && empty.free_bytes == 65528);
    thread_free(NULL);
    CHECK(same_heap(&empty));

    /* Keep an aligned top even for the undersized frame test. */
    uint32_t words[9] __attribute__((aligned(16)));
    CHECK(((uintptr_t)words & 15u) == 0);
    for (unsigned i = 0; i < 9; ++i) {
        words[i] = 0xaaaaaaaa;
    }
    struct thread probe = { .state = THREAD_NEW, .stack_size = 24 };
    CHECK(!thread_prepare_context(NULL, test_trampoline, test_fallback));
    CHECK(!thread_prepare_context(&probe, test_trampoline, test_fallback));
    probe.stack_base = (uint8_t *)&words[2];
    CHECK(!thread_prepare_context(&probe, NULL, test_fallback));
    CHECK(!thread_prepare_context(&probe, test_trampoline, NULL));
    probe.state = THREAD_READY;
    CHECK(!thread_prepare_context(&probe, test_trampoline, test_fallback));
    probe.state = THREAD_NEW;
    probe.stack_size = 28; /* Misaligned top. */
    CHECK(!thread_prepare_context(&probe, test_trampoline, test_fallback));
    probe.stack_size = UINTPTR_MAX - (uintptr_t)probe.stack_base + 1u;
    CHECK(!thread_prepare_context(&probe, test_trampoline, test_fallback));
    probe.stack_base = (uint8_t *)&words[3];
    probe.stack_size = 20;
    CHECK(!thread_prepare_context(&probe, test_trampoline, test_fallback));
    CHECK(!probe.saved_esp);
    for (unsigned i = 0; i < 9; ++i) {
        CHECK(words[i] == 0xaaaaaaaa);
    }
    probe.stack_base = (uint8_t *)&words[2];
    probe.stack_size = 24;
    CHECK(thread_prepare_context(&probe, test_trampoline, test_fallback));
    CHECK(probe.saved_esp == &words[2]);
    CHECK(words[1] == 0xaaaaaaaa && words[8] == 0xaaaaaaaa);

    /* Exhaust the heap before descriptor allocation. */
    void *full = kmalloc(empty.free_bytes);
    CHECK(full && heap_get_stats(&before));
    CHECK(!thread_alloc() && same_heap(&before));
    kfree(full);
    CHECK(same_heap(&empty));

    for (unsigned i = 0; i < 7; ++i) {
        struct thread *t = thread_alloc();
        CHECK(t && t->state == THREAD_NEW && !t->saved_esp);
        CHECK(!thread_switch_to(t));
        CHECK(!t->id && !t->entry && !t->arg && !t->next);
        /* Each 8248-byte pair shifts the next base by 8 modulo 16. */
        CHECK(t->stack_base && t->stack_size == (i % 2 ? 8200u : 8192u));
        uintptr_t base = (uintptr_t)t->stack_base;
        uintptr_t top = base + t->stack_size;
        CHECK(top % 16 == 0);
        for (unsigned j = 0; j < i; ++j) {
            uintptr_t other = (uintptr_t)threads[j]->stack_base;
            CHECK(top <= other || other + threads[j]->stack_size <= base);
        }
        t->stack_base[0] = i;
        t->stack_base[t->stack_size - 1] = i + 1;
        threads[i] = t;
    }

    /* The eighth descriptor fits, but its stack cannot fit. */
    CHECK(heap_get_stats(&before) && before.free_bytes == 7800 - 8);
    CHECK(!thread_alloc() && same_heap(&before));
    for (unsigned i = 0; i < 7; ++i) {
        struct thread *t = threads[i];
        CHECK(t->stack_base[0] == i && t->stack_base[t->stack_size - 1] == i + 1);
        thread_free(t);
    }
    CHECK(same_heap(&empty));

    /* A 16-byte payload plus its 8-byte header shifts alignment by 8. */
    for (unsigned i = 0; i < 1000; ++i) {
        void *padding = kmalloc(16);
        CHECK(padding);
        struct thread *t = thread_alloc();
        CHECK(t && t->stack_base && t->stack_size == 8200);
        CHECK(((uintptr_t)t->stack_base + t->stack_size) % 16 == 0);
        CHECK(!t->saved_esp && !t->id && t->state == THREAD_NEW);
        t->id = 42; /* Check initialization on reuse. */
        thread_free(t);
        kfree(padding);
        CHECK(same_heap(&empty));
    }
    /* Check both possible stack sizes and the padding beyond the usable top. */
    for (unsigned i = 0; i < 2; ++i) {
        struct thread *t = thread_alloc();
        CHECK(t && t->stack_size == (i ? 8200u : 8192u));
        threads[i] = t;
        for (size_t j = 0; j < 8200; ++j) {
            t->stack_base[j] = 0xaa;
        }
        CHECK(thread_prepare_context(t, test_trampoline, test_fallback));
        CHECK(!thread_prepare_context(t, test_fallback, test_trampoline));
        uint32_t *frame = t->saved_esp;
        CHECK(t->state == THREAD_NEW);
        CHECK((uint8_t *)frame == t->stack_base + t->stack_size - 24);
        CHECK(((uintptr_t)frame + 20 + 4) % 16 == 0);
        CHECK(!frame[0] && !frame[1] && !frame[2] && !frame[3]);
        CHECK(frame[4] == (uintptr_t)test_trampoline);
        CHECK(frame[5] == (uintptr_t)test_fallback);
        for (size_t j = 0; j < 8200; ++j) {
            if (j < t->stack_size - 24 || j >= t->stack_size) {
                CHECK(t->stack_base[j] == 0xaa);
            }
        }
    }
    thread_free(threads[0]);
    thread_free(threads[1]);
    CHECK(same_heap(&empty));
    boot = thread_current();
    CHECK(boot && !boot->id && boot->state == THREAD_RUNNING && !boot->saved_esp);
    CHECK(selection_matches(NULL));
    thread_yield();
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(!boot->saved_esp && !boot->next && same_heap(&empty));
    printk("[scheduler] Single thread yield: PASS\n");
    CHECK(thread_test_idle_context());
    CHECK(idle_selection_matches());
    CHECK(thread_current() == boot && !boot->next && selection_matches(NULL));
    CHECK(thread_test_idle_context() && same_heap(&empty));
    printk("[scheduler] Idle selection: PASS\n");
    CHECK(!thread_init() && !thread_switch_to(NULL) && !thread_switch_to(boot));
    CHECK(thread_test_idle_context());
    CHECK(!thread_create(NULL, &visits) && same_heap(&empty));
    CHECK(!boot->next && thread_current() == boot);

    /* Leave room for the descriptor alone, then for neither allocation. */
    for (unsigned i = 0; i < 2; ++i) {
        size_t remaining = i == 0 ? sizeof(struct thread) + 8 : 0;
        void *reserve = kmalloc(empty.free_bytes - remaining);
        CHECK(reserve && heap_get_stats(&before));
        CHECK(!thread_create(test_worker, &visits));
        CHECK(same_heap(&before) && !boot->next && thread_current() == boot);
        kfree(reserve);
        CHECK(same_heap(&empty));
    }

    for (unsigned i = 0; i < WORKERS; ++i) {
        void *arg = i == 1 ? NULL : &patterns[i];
        struct thread *t = thread_create(test_worker, arg);
        CHECK(t && t->id == i + 1 && t->entry == test_worker && t->arg == arg);
        CHECK(t->state == THREAD_READY && t->saved_esp && !t->next);
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING && !visits);
        CHECK(heap_get_stats(&before));
        CHECK(!thread_create(NULL, NULL) && same_heap(&before) && !t->next);
        uintptr_t base = (uintptr_t)t->stack_base;
        for (unsigned j = 0; j < i; ++j) {
            uintptr_t other = (uintptr_t)workers[j]->stack_base;
            CHECK(base + t->stack_size <= other || other + workers[j]->stack_size <= base);
        }
        *(volatile uint32_t *)t->stack_base = patterns[i];
        workers[i] = t;
        CHECK(selection_matches(workers[0]));
    }

    uint32_t used = pmm_get_used_frames();
    uint32_t free_frames = pmm_get_free_frames();
    /* Exercise selection in isolation. Restore all states before switching. */
    workers[0]->state = THREAD_NEW;
    CHECK(selection_matches(workers[1]));
    workers[1]->state = THREAD_TERMINATED;
    CHECK(selection_matches(workers[2]));
    workers[2]->state = THREAD_BLOCKED;
    CHECK(selection_matches(NULL));
    for (unsigned i = 0; i < WORKERS; ++i) {
        workers[i]->state = THREAD_READY;
    }
    CHECK(selection_matches(workers[0]));
    CHECK(same_heap(&before));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[thread] Round Robin selection: PASS\n");

    volatile uint32_t boot_marker = 0xabcdef01;
    for (unsigned round = 0; round < YIELD_ROUNDS; ++round) {
        thread_yield();
        CHECK(boot_marker == 0xabcdef01 && valid_contexts(boot));
        CHECK(visits == (round + 1) * WORKERS);
        CHECK(same_heap(&before));
        CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
        printk("[scheduler] Boot -> A -> B -> C -> Boot\n");
    }
    printk("[scheduler] Round Robin: PASS\n");

    record_visits = true;
    for (unsigned n = 0; n < sizeof(cases) / sizeof(cases[0]); ++n) {
        uint32_t *saved[WORKERS];
        unsigned previous[WORKERS];
        uint32_t *boot_esp = boot->saved_esp;
        blocked = cases[n].blocked;
        for (unsigned i = 0; i < WORKERS; ++i) {
            struct thread *t = workers[i];
            previous[i] = runs[i];
            t->state = (blocked & (1u << i)) ? THREAD_BLOCKED : THREAD_READY;
            if (t->state == THREAD_BLOCKED) {
                saved[i] = t->saved_esp;
                CHECK(t->stack_size <= sizeof(snapshots[i]));
                for (size_t j = 0; j < t->stack_size; ++j) {
                    snapshots[i][j] = t->stack_base[j];
                }
            }
        }

        visits = 0;
        CHECK(valid_contexts(boot));
        thread_yield();
        CHECK(valid_contexts(boot) && boot_marker == 0xabcdef01);
        trace[visits] = '\0';
        for (unsigned j = 0; j <= visits; ++j) {
            CHECK(trace[j] == cases[n].order[j]);
        }
        if (!visits) {
            CHECK(boot->saved_esp == boot_esp);
        }
        for (unsigned i = 0; i < WORKERS; ++i) {
            struct thread *t = workers[i];
            if (blocked & (1u << i)) {
                CHECK(runs[i] == previous[i] && t->saved_esp == saved[i]);
                for (size_t j = 0; j < t->stack_size; ++j) {
                    CHECK(t->stack_base[j] == snapshots[i][j]);
                }
            } else {
                CHECK(runs[i] == previous[i] + 1);
            }
        }
        CHECK(same_heap(&before));
        CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
        printk("[scheduler] Case %u: %s PASS\n", n + 1, visits ? trace : "Boot only");
    }
    /* Three workers plus Boot give four transfers per fully ready round.
     * The final series runs all eight blocked masks in descending order. */
    const unsigned rounds[] = { 25000, 250000, 100000 };
    for (unsigned series = 0; series < 3; ++series) {
        bool dynamic = series == 2;
        unsigned start[WORKERS];
        unsigned transfers_done = 0;
        for (unsigned i = 0; i < WORKERS; ++i) {
            start[i] = runs[i];
        }
        for (unsigned round = 0; round < rounds[series]; ++round) {
            if (dynamic) {
                blocked = 7 - (round % 8);
                for (unsigned i = 0; i < WORKERS; ++i) {
                    workers[i]->state = (blocked & (1u << i)) ? THREAD_BLOCKED : THREAD_READY;
                }
            }
            visits = 0;
            CHECK(thread_test_yield(boot_marker));
            CHECK(boot_marker == 0xabcdef01 && valid_contexts(boot));

            /* Compare actual arrivals with list order, independently of the picker. */
            unsigned pos = 0;
            for (unsigned i = 0; i < WORKERS; ++i) {
                if (!(blocked & (1u << i))) {
                    CHECK(pos < visits && trace[pos] == (char)('A' + i));
                    ++pos;
                }
            }
            CHECK(visits == pos);
            if (visits) {
                transfers_done += visits + 1;
            }
        }
        unsigned per_worker = dynamic ? rounds[series] / 2 : rounds[series];
        for (unsigned i = 0; i < WORKERS; ++i) {
            CHECK(runs[i] - start[i] == per_worker);
        }
        /* Each eight-mask cycle has 12 worker visits and 7 returns to Boot. */
        CHECK(transfers_done == (dynamic ? rounds[series] / 8 * 19 : rounds[series] * 4));
        CHECK(same_heap(&before));
        CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
        printk("[scheduler] %u transfers, %u visits per worker: PASS\n",
               transfers_done, per_worker);
    }
    record_visits = false;
    thread_yield();
    CHECK(valid_contexts(boot) && same_heap(&before));
    printk("[scheduler] Register probes: PASS\n");

    /* Resume the same workers for the independent manual switching tests. */
    const unsigned transfers[] = { 7, 100000, 1000000 };
    unsigned expected = 0;
    for (unsigned series = 0; series < 3; ++series) {
        target = transfers[series];
        visits = 0;
        CHECK(valid_contexts(boot));
        CHECK(thread_switch_to(workers[0]));
        CHECK(boot_marker == 0xabcdef01 && valid_contexts(boot));
        CHECK(visits + 1 == target);
        expected += (target - 1) / WORKERS;
        for (unsigned i = 0; i < WORKERS; ++i) {
            CHECK(totals[i] == expected);
        }
        CHECK(same_heap(&before));
        CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
        printk("[thread] %u transfers, %u visits per worker: PASS\n",
               target, visits / WORKERS);
    }
    /* Keep the manual workers suspended. Only Boot and the new peer run. */
    for (unsigned i = 0; i < WORKERS; ++i) {
        workers[i]->state = THREAD_BLOCKED;
    }
    scheduler_enable();
    pic_register_handler(0, request_irq);
    pic_unmask_irq(0);
    CHECK(thread_test_irq()); /* No READY peer. */
    CHECK(deliveries == 1);
    deliveries = 0;
    struct thread *peer = thread_create(irq_worker, NULL);
    CHECK(peer);
    pic_unmask_irq(0);
    CHECK(thread_test_irq()); /* Boot IRQ -> new peer -> Boot IRQ. */
    CHECK(stage == 1 && deliveries == 2 && thread_current() == boot);
    cpu_interrupts_enable();
    thread_yield(); /* Resume the peer's IRQ frame. */
    CHECK(stage == 2);

    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    pic_unmask_irq(0);
    CHECK(thread_test_irq()); /* Resume a suspended yield from IRQ exit. */
    CHECK(stage == 3 && deliveries == 3);
    cpu_interrupts_enable();

    preempt_disable();
    preempt_disable();
    cpu_interrupts_disable();
    pic_unmask_irq(0);
    cpu_enable_and_halt();
    CHECK(deliveries == 4 && stage == 3);
    preempt_enable();
    CHECK(stage == 3);
    preempt_enable();
    CHECK(stage == 4);

    preempt_disable();
    cpu_interrupts_disable();
    pic_unmask_irq(0);
    cpu_enable_and_halt();
    uint32_t outer = thread_irq_save();
    uint32_t inner = thread_irq_save();
    CHECK((outer & EFLAGS_IF) && !(inner & EFLAGS_IF));
    preempt_enable(); /* IF=0, defer until the outer restore. */
    thread_irq_restore(inner);
    CHECK(stage == 4 && deliveries == 5);
    thread_irq_restore(outer);
    CHECK(stage == 5 && (cpu_interrupts_save() & EFLAGS_IF));
    CHECK(boot_marker == 0xabcdef01 && peer->state == THREAD_READY);
    printk("[scheduler] IRQ return and deferred requests: PASS\n");

    pic_register_handler(0, single_tick_irq);
    uint32_t start = pit_get_ticks();
    peer->state = THREAD_BLOCKED;
    for (unsigned i = 0; i < SCHEDULER_QUANTUM_TICKS; ++i) {
        CHECK(run_tick() && stage == 5);
    }
    peer->state = THREAD_READY;
    for (unsigned i = 1; i < SCHEDULER_QUANTUM_TICKS; ++i) {
        CHECK(run_tick() && stage == 5);
    }
    CHECK(run_tick() && stage == 6);

    preempt_disable();
    for (unsigned i = 0; i < SCHEDULER_QUANTUM_TICKS + 2; ++i) {
        CHECK(run_tick() && stage == 6);
    }
    /* The probe returns with IF clear. Allow the final release to switch. */
    cpu_interrupts_enable();
    preempt_enable();
    CHECK(stage == 7 && (cpu_interrupts_save() & EFLAGS_IF));
    for (unsigned i = 1; i < SCHEDULER_QUANTUM_TICKS; ++i) {
        CHECK(run_tick() && stage == 7);
    }
    CHECK(run_tick() && stage == 8);
    CHECK(pit_get_ticks() - start == 4 * SCHEDULER_QUANTUM_TICKS + 2);
    printk("[scheduler] PIT quantum and deferred expiry: PASS\n");

    /* Hold two nested guards for two extra ticks after each expiry. */
    start = pit_get_ticks();
    for (unsigned round = 0; round < GUARDED_ROUNDS; ++round) {
        unsigned prior = stage;
        preempt_disable();
        preempt_disable();
        for (unsigned tick = 0; tick < SCHEDULER_QUANTUM_TICKS + 2; ++tick) {
            CHECK(run_tick() && stage == prior);
        }
        cpu_interrupts_enable();
        preempt_enable();
        CHECK(stage == prior);
        preempt_enable();
        CHECK((cpu_interrupts_save() & EFLAGS_IF) && stage == prior + 1);
    }
    CHECK(pit_get_ticks() - start == GUARDED_ROUNDS * (SCHEDULER_QUANTUM_TICKS + 2));
    printk("[scheduler] Nested deferred expiry x %u: PASS\n", GUARDED_ROUNDS);

    /* Rejections must leave Boot running and both saved stacks untouched. */
    uint32_t *old_boot_esp = boot->saved_esp;
    uint32_t *peer_esp = peer->saved_esp;
    peer->state = THREAD_BLOCKED;
    CHECK(!thread_test_block(false) && peer->state == THREAD_BLOCKED);
    peer->state = THREAD_READY;
    peer->saved_esp = NULL;
    CHECK(!thread_test_block(false) && !peer->saved_esp);
    peer->saved_esp = peer_esp;
    preempt_disable();
    CHECK(!thread_test_block(false));
    preempt_enable();
    uint32_t guard = thread_irq_save();
    CHECK(!thread_test_block(false));
    thread_irq_restore(guard);
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(boot->saved_esp == old_boot_esp && peer->saved_esp == peer_esp);
    CHECK(peer->state == THREAD_READY && !(cpu_interrupts_save() & EFLAGS_IF));

    unsigned before_block = stage;
    cpu_interrupts_enable();
    CHECK(thread_test_block(false));
    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    CHECK(boot_woken && stage == before_block + 1 && boot_marker == 0xabcdef01);
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(peer->state == THREAD_READY && thread_test_idle_context());
    printk("[scheduler] Blocking handoff and wakeup: PASS\n");

    /* Start at a fresh quantum. The four earlier workers remain blocked. */
    peer->state = THREAD_BLOCKED;
    for (unsigned i = 0; i < WORKERS; ++i) {
        spinners[i] = thread_create(thread_test_spin, &progress[i]);
        CHECK(spinners[i]);
        *(volatile uint32_t *)spinners[i]->stack_base = patterns[i];
    }
    CHECK(heap_get_stats(&before));
    used = pmm_get_used_frames();
    free_frames = pmm_get_free_frames();
    start = pit_get_ticks();
    pic_register_handler(0, observe_tick);
    pic_unmask_irq(0);
    cpu_interrupts_enable();
    while (observed < SPIN_TICKS) {
        /* Boot competes for CPU time just like the three workers. */
    }
    CHECK(cpu_interrupts_save() & EFLAGS_IF);
    pic_register_handler(0, timer_handler);
    CHECK(pit_get_ticks() - start == SPIN_TICKS);
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(boot_marker == 0xabcdef01);
    CHECK(observed == SPIN_TICKS && !first_bad_tick);
    CHECK(same_heap(&before));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[scheduler] Heap and PMM stable: PASS\n");
    for (unsigned i = 0; i < WORKERS; ++i) {
        struct thread *t = spinners[i];
        uintptr_t base = (uintptr_t)t->stack_base;
        uintptr_t esp = (uintptr_t)t->saved_esp;
        CHECK(t->state == THREAD_READY && *(volatile uint32_t *)base == patterns[i]);
        CHECK(esp >= base + 4 && esp <= base + t->stack_size - 20);
        CHECK(completed[i] == SPIN_ROUNDS);
        printk("[scheduler] Worker %u: %u active slices\n", i, completed[i]);
    }
    printk("[scheduler] Boot A B C x %u, %u ticks without yield: PASS\n",
           SPIN_ROUNDS, SPIN_TICKS);
    CHECK(thread_test_idle_context());
    printk("[thread] Idle context intact: PASS\n");
    /* Only Boot remains runnable. Re-enter Idle to resume its saved IRQ frame. */
    for (unsigned i = 0; i < WORKERS; ++i) {
        spinners[i]->state = THREAD_BLOCKED;
    }
    pic_register_handler(0, wake_boot);
    pic_unmask_irq(0);
    for (unsigned pass = 0; pass < 3; ++pass) {
        wake_tick = pass == 0 ? 1 : SCHEDULER_QUANTUM_TICKS + 1;
        idle_ticks = 0;
        start = pit_get_ticks();
        CHECK(thread_test_block(true));
        CHECK(!(cpu_interrupts_save() & EFLAGS_IF));
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(boot_marker == 0xabcdef01);
        CHECK(idle_ticks == wake_tick);
        CHECK(pass != 0 || pending_seen);
        CHECK(pit_get_ticks() - start == idle_ticks);
    }
    pic_mask_irq(0);
    pic_register_handler(0, timer_handler);
    printk("[scheduler] Pending IRQ0 before STI: PASS\n");
    printk("[scheduler] Idle wait and IRQ0 wakeup: PASS\n");
    pic_register_handler(0, wake_pair);
    /* Keep both one-round wake orders, then run A and B alone. */
    const unsigned pair_runs[] = { 1, 1, SPIN_ROUNDS };
    for (unsigned pass = 0; pass < sizeof(pair_runs) / sizeof(pair_runs[0]); ++pass) {
        reverse_wakeup = pass == 1;
        pair_rounds = pair_runs[pass];
        pair_completed[0] = pair_completed[1] = 0;
        idle_ticks = 0;
        CHECK(spinners[0]->next == spinners[1]);
        for (unsigned i = 0; i < WORKERS; ++i) {
            last_progress[i] = progress[i];
        }
        start = pit_get_ticks();
        pic_unmask_irq(0);
        CHECK(thread_test_block(true));
        CHECK(!(cpu_interrupts_save() & EFLAGS_IF));
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(boot_marker == 0xabcdef01 && !pair_failed);
        CHECK(idle_ticks == 1 + 2 * pair_rounds * SCHEDULER_QUANTUM_TICKS);
        CHECK(pit_get_ticks() - start == idle_ticks);
        CHECK(spinners[2]->state == THREAD_BLOCKED && progress[2] == last_progress[2]);
        for (unsigned i = 0; i < 2; ++i) {
            struct thread *t = spinners[i];
            uintptr_t base = (uintptr_t)t->stack_base;
            uintptr_t esp = (uintptr_t)t->saved_esp;
            CHECK(t->state == THREAD_READY && *(volatile uint32_t *)base == patterns[i]);
            CHECK(esp >= base + 4 && esp <= base + t->stack_size - 20);
            CHECK(pair_completed[i] == pair_rounds);
            t->state = THREAD_BLOCKED;
        }
    }
    pic_register_handler(0, timer_handler);
    CHECK(same_heap(&before));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[scheduler] Idle to A B Boot in both wake orders: PASS\n");
    printk("[scheduler] A B x %u, %u ticks without yield: PASS\n",
           SPIN_ROUNDS, 2 * SPIN_ROUNDS * SCHEDULER_QUANTUM_TICKS);
    /* Two ticks exercise both an ordinary IRET and a wakeup on each round. */
    struct thread *idle = observed_idle;
    CHECK(idle && idle->state == THREAD_READY);
    uintptr_t base = (uintptr_t)idle->stack_base;
    volatile uint32_t *idle_guard = (volatile uint32_t *)base;
    *idle_guard = 0x1d1e1d1e;
    CHECK(heap_get_stats(&before));
    used = pmm_get_used_frames();
    free_frames = pmm_get_free_frames();
    wake_tick = 2;
    start = pit_get_ticks();
    pic_register_handler(0, wake_boot);
    pic_unmask_irq(0);
    for (unsigned round = 0; round < IDLE_ROUNDS; ++round) {
        idle_ticks = 0;
        CHECK(thread_test_idle_round(boot_marker + round));
        CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
        CHECK(boot_marker == 0xabcdef01 && idle_ticks == wake_tick);
        CHECK(observed_idle == idle && idle->state == THREAD_READY);
        uintptr_t esp = (uintptr_t)idle->saved_esp;
        CHECK(esp >= base + 4 && esp <= base + idle->stack_size - 20);
        CHECK(*idle_guard == 0x1d1e1d1e);
    }
    pic_mask_irq(0);
    pic_register_handler(0, timer_handler);
    CHECK(pit_get_ticks() - start == IDLE_ROUNDS * wake_tick);
    CHECK(same_heap(&before));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[scheduler] Idle x %u, %u ticks, context and memory: PASS\n",
           IDLE_ROUNDS, IDLE_ROUNDS * wake_tick);
    /* Reuse the suspended manual workers. A -> B -> Boot, then C -> Idle. */
    terminating = true;
    workers[0]->state = THREAD_READY;
    workers[1]->state = THREAD_READY;
    old_boot_esp = boot->saved_esp;
    CHECK(!thread_test_terminate());
    CHECK(boot->saved_esp == old_boot_esp && boot->state == THREAD_RUNNING);
    CHECK(thread_current() == boot && thread_test_pick_next() == workers[0]);
    CHECK(thread_switch_to(workers[0]));
    CHECK(exit_order == 2 && thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(!thread_test_pick_next() && boot_marker == 0xabcdef01);

    /* A and B are still linked. Do all checks using their pointers now. */
    for (unsigned i = 0; i < 2; ++i) {
        struct thread *t = workers[i];
        CHECK(t->state == THREAD_TERMINATED && t->saved_esp);
        CHECK(t->next == workers[i + 1] && !thread_switch_to(t));
    }
    pic_register_handler(0, single_tick_irq);
    for (unsigned i = 0; i < SCHEDULER_QUANTUM_TICKS; ++i) {
        thread_yield();
        CHECK(run_tick());
        CHECK(thread_current() == boot && !thread_test_pick_next());
    }
    pic_register_handler(0, timer_handler);
    CHECK(boot_marker == 0xabcdef01 && !(cpu_interrupts_save() & EFLAGS_IF));
    CHECK(same_heap(&before));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);

    /* C exits to Idle, which can release all three before Boot resumes. */
    peer_esp = peer->saved_esp;
    uint32_t *blocked_esp[WORKERS];
    workers[2]->state = THREAD_READY;
    for (unsigned i = 0; i < WORKERS; ++i) {
        workers[i] = NULL;
        blocked_esp[i] = spinners[i]->saved_esp;
    }
    idle_ticks = 0;
    pic_register_handler(0, wake_boot);
    pic_unmask_irq(0);
    CHECK(thread_test_block(false));
    pic_mask_irq(0);
    pic_register_handler(0, timer_handler);
    CHECK(exit_order == WORKERS && idle_rejected && idle_ticks == wake_tick);
    CHECK(thread_current() == boot && boot->state == THREAD_RUNNING);
    CHECK(!(cpu_interrupts_save() & EFLAGS_IF) && boot_marker == 0xabcdef01);
    CHECK(idle->state == THREAD_READY && *idle_guard == 0x1d1e1d1e);
    CHECK(boot->next == peer && peer->next == spinners[0]);
    CHECK(peer->state == THREAD_BLOCKED && peer->saved_esp == peer_esp);
    CHECK(!thread_test_pick_next());
    for (unsigned i = 0; i < WORKERS; ++i) {
        struct thread *t = spinners[i];
        CHECK(t->next == (i + 1 < WORKERS ? spinners[i + 1] : NULL));
        CHECK(t->state == THREAD_BLOCKED && t->saved_esp == blocked_esp[i]);
        CHECK(*(volatile uint32_t *)t->stack_base == patterns[i]);
    }
    heap_stats_t after;
    CHECK(heap_get_stats(&after));
    CHECK(after.used_bytes + WORKERS * (sizeof(struct thread) + 8200u) == before.used_bytes);
    printk("[scheduler] Termination handoff to peer and Idle: PASS\n");
    printk("[thread] Worker return and explicit exit: PASS\n");
    peer->state = THREAD_READY;
    CHECK(thread_test_pick_next() == peer);
    unsigned prior_stage = stage;
    thread_yield();
    CHECK(stage == prior_stage + 1 && thread_current() == boot);
    CHECK(boot_marker == 0xabcdef01 && *idle_guard == 0x1d1e1d1e);
    CHECK(!(cpu_interrupts_save() & EFLAGS_IF) && same_heap(&after));
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free_frames);
    printk("[thread] Reap adjacent workers, preserve live contexts: PASS\n");
    printk("[thread] PASS\n");
}
