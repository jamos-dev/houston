#include "kernel/tests/thread_test.h"
#include "kernel/thread.h"
#include "arch/i386/context.h"
#include "kernel/console/printk.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        printk("[thread] FAIL at line %u\n", (unsigned)__LINE__); \
        return; \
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
    }
}

void thread_run_tests(void)
{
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
    CHECK(!thread_init() && !thread_switch_to(NULL) && !thread_switch_to(boot));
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
    /* The three suspended workers retain their stacks. */
    printk("[thread] PASS\n");
}
