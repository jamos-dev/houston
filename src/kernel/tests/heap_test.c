/* Houston - kernel heap integration tests */
#include "kernel/tests/heap_test.h"
#include "kernel/console/printk.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"

/* Expected layout of the fixed 64 KiB heap on i386. */
#define HEAP_BYTES (HEAP_PAGE_COUNT * PMM_PAGE_SIZE)
#define HEADER_BYTES 8u
#define MAX_PAYLOAD (HEAP_BYTES - HEADER_BYTES)
#define MIN_BLOCK 16u
#define BLOCK_COUNT (HEAP_BYTES / MIN_BLOCK)
#define FIRST_PAYLOAD (HEAP_BASE + HEADER_BYTES)

static const char *current_test;

#define CHECK(condition) do { \
    if (!(condition)) { \
        printk("[HEAP TEST] FAIL: %s, line %u\n", current_test, (unsigned)__LINE__); \
        printk("[HEAP TEST] Reason: %s\n", #condition); \
        return false; \
    } \
} while (0)

static bool test_initial_state(void)
{
    CHECK(heap_test_is_empty());
    CHECK(!heap_init());
    CHECK(heap_test_is_empty());
    return true;
}

static bool test_basic_allocation(void)
{
    uint8_t *p = kmalloc(128);
    CHECK((uintptr_t)p == FIRST_PAYLOAD);
    p[0] = 42;
    p[127] = 17;
    CHECK(p[0] == 42 && p[127] == 17);
    kfree(p);
    return true;
}

static bool test_alignment(void)
{
    for (size_t size = 1; size <= 32; ++size) {
        void *a = kmalloc(size);
        void *b = kmalloc(1);
        CHECK(a && b);
        CHECK((uintptr_t)b % 8 == 0);
        CHECK((uintptr_t)b - (uintptr_t)a == HEADER_BYTES + ((size + 7) / 8) * 8);
        kfree(a);
        kfree(b);
    }
    return true;
}

static bool test_splitting(void)
{
    for (size_t tail = 0; tail <= 24; tail += 8) {
        void *a = kmalloc(MAX_PAYLOAD - tail);
        CHECK(a);
        void *b = kmalloc(tail < MIN_BLOCK ? 1 : tail - HEADER_BYTES);
        if (tail < MIN_BLOCK) {
            CHECK(!b);
        } else {
            CHECK((uintptr_t)b == FIRST_PAYLOAD + HEAP_BYTES - tail);
        }
        CHECK(!kmalloc(1));
        kfree(b);
        kfree(a);
    }
    return true;
}

static bool test_first_fit(void)
{
    void *small = kmalloc(8);
    void *left = kmalloc(8);
    void *hole = kmalloc(128);
    void *right = kmalloc(8);
    CHECK(small && left && hole && right);
    kfree(small);
    kfree(hole);
    void *p = kmalloc(64);
    CHECK(p == hole);
    kfree(left);
    kfree(p);
    kfree(right);
    return true;
}

static bool test_coalescing(void)
{
    /* Bit 0 frees the left neighbor, bit 1 frees the right neighbor. */
    for (unsigned mask = 0; mask < 4; ++mask) {
        void *a = kmalloc(128);
        void *b = kmalloc(256);
        void *c = kmalloc(512);
        uint8_t *guard = kmalloc(MAX_PAYLOAD - 136 - 264 - 520);
        CHECK(a && b && c && guard);
        guard[0] = 77;
        size_t span = 264;
        if (mask & 1) {
            kfree(a);
            span += 136;
        }
        if (mask & 2) {
            kfree(c);
            span += 520;
        }
        kfree(b);
        void *merged = kmalloc(span - HEADER_BYTES);
        CHECK(merged == ((mask & 1) ? a : b));
        CHECK(!kmalloc(1) && guard[0] == 77);
        kfree(merged);
        if (!(mask & 1)) {
            kfree(a);
        }
        if (!(mask & 2)) {
            kfree(c);
        }
        kfree(guard);
        CHECK(heap_test_is_empty());
    }
    return true;
}

static bool test_data_integrity(void)
{
    /* Both payloads cross page boundaries. */
    uint8_t *a = kmalloc(PMM_PAGE_SIZE);
    void *middle = kmalloc(256);
    uint8_t *b = kmalloc(PMM_PAGE_SIZE);
    CHECK(a && middle && b);
    for (size_t i = 0; i < PMM_PAGE_SIZE; ++i) {
        a[i] = (uint8_t)i;
        b[i] = (uint8_t)~i;
    }
    kfree(middle);
    uint8_t *p = kmalloc(100);
    CHECK(p == middle);
    for (size_t i = 0; i < 100; ++i) {
        p[i] = 0x55;
    }
    kfree(p);
    for (size_t i = 0; i < PMM_PAGE_SIZE; ++i) {
        CHECK(a[i] == (uint8_t)i && b[i] == (uint8_t)~i);
    }
    kfree(b);
    kfree(a);
    return true;
}

static bool test_boundary_sizes(void)
{
    CHECK(!kmalloc(0));
    CHECK(!kmalloc(MAX_PAYLOAD + 1));
    CHECK(!kmalloc(SIZE_MAX));
    uint8_t *p = kmalloc(MAX_PAYLOAD);
    CHECK(p);
    p[MAX_PAYLOAD - 1] = 123;
    CHECK(p[MAX_PAYLOAD - 1] == 123);
    kfree(p);
    return true;
}

static bool test_invalid_pointers(void)
{
    uint32_t *p = kmalloc(MAX_PAYLOAD);
    CHECK(p);
    /* A plausible header inside the payload must not be trusted. */
    p[0] = MIN_BLOCK;
    p[1] = 0;
    kfree(NULL);
    kfree((void *)(HEAP_BASE + HEAP_BYTES));
    kfree((uint8_t *)p + 1);
    kfree(p + 2);
    CHECK(p[0] == MIN_BLOCK && p[1] == 0);
    CHECK(!kmalloc(1));
    kfree(p);
    kfree(p);
    return true;
}

static bool test_exhaustion(void)
{
    void *a = kmalloc(MAX_PAYLOAD - MIN_BLOCK);
    CHECK(a && !kmalloc(9));
    void *b = kmalloc(8);
    CHECK(b && !kmalloc(1));
    kfree(a);
    kfree(b);
    return true;
}

static bool test_fragmentation(void)
{
    void *a = kmalloc(16384);
    void *middle = kmalloc(32768);
    /* Fill the rest so neither free end can satisfy a 20000-byte request. */
    void *b = kmalloc(HEAP_BYTES - 16384 - 32768 - 3 * HEADER_BYTES);
    CHECK(a && middle && b);
    kfree(a);
    kfree(b);
    CHECK(!kmalloc(20000));
    kfree(middle);
    void *p = kmalloc(20000);
    CHECK(p);
    kfree(p);
    return true;
}

static bool stress_pass(unsigned start, unsigned stride)
{
    /* Derive addresses from verified spacing instead of using a large stack array. */
    for (unsigned i = 0; i < BLOCK_COUNT; ++i) {
        uint8_t *p = kmalloc(1);
        CHECK((uintptr_t)p == FIRST_PAYLOAD + i * MIN_BLOCK);
        *p = (uint8_t)i;
    }
    CHECK(!kmalloc(1));
    unsigned slot = start;
    for (unsigned i = 0; i < BLOCK_COUNT; ++i) {
        uint8_t *p = (uint8_t *)(FIRST_PAYLOAD + slot * MIN_BLOCK);
        CHECK(*p == (uint8_t)slot);
        kfree(p);
        slot = (slot + stride) % BLOCK_COUNT;
    }
    CHECK(heap_test_is_empty());
    return true;
}

static bool test_stress(void)
{
    /* Each odd stride visits all 4096 slots once, including wraparound. */
    return stress_pass(0, 1) &&
           stress_pass(BLOCK_COUNT - 1, BLOCK_COUNT - 1) &&
           stress_pass(11, 2017);
}

static bool check_stats(size_t used, size_t blocks, size_t free_blocks)
{
    heap_stats_t stats;
    CHECK(heap_get_stats(&stats));
    CHECK(stats.total_bytes == HEAP_BYTES);
    CHECK(stats.used_bytes == used);
    CHECK(stats.block_count == blocks);
    CHECK(stats.free_block_count == free_blocks);
    CHECK(stats.metadata_bytes == blocks * HEADER_BYTES);
    CHECK(stats.free_bytes == HEAP_BYTES - used - blocks * HEADER_BYTES);
    CHECK(stats.total_bytes == stats.used_bytes + stats.free_bytes + stats.metadata_bytes);
    return true;
}

static bool test_stats(void)
{
    CHECK(!heap_get_stats(NULL));
    CHECK(check_stats(0, 1, 1));

    void *a = kmalloc(1);
    CHECK(a);
    CHECK(check_stats(8, 2, 1));
    uint8_t *b = kmalloc(9);
    CHECK(b);
    b[8] = 42;
    CHECK(check_stats(24, 3, 1));
    kfree(a);
    CHECK(check_stats(16, 3, 2));
    CHECK(b[8] == 42);
    kfree(b);
    CHECK(check_stats(0, 1, 1));

    /* Eight bytes cannot form a separate block. */
    void *full = kmalloc(MAX_PAYLOAD - 8);
    CHECK(full);
    CHECK(check_stats(MAX_PAYLOAD, 1, 0));
    CHECK(!kmalloc(1));
    kfree(full);
    return check_stats(0, 1, 1);
}

bool heap_run_tests(void)
{
    static const struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"Initial state", test_initial_state},
        {"Basic allocation", test_basic_allocation},
        {"Alignment", test_alignment},
        {"Block splitting", test_splitting},
        {"First fit", test_first_fit},
        {"Coalescing", test_coalescing},
        {"Data integrity", test_data_integrity},
        {"Boundary sizes", test_boundary_sizes},
        {"Invalid pointers", test_invalid_pointers},
        {"Heap exhaustion", test_exhaustion},
        {"Fragmentation", test_fragmentation},
        {"Stress test", test_stress},
        {"Heap statistics", test_stats}
    };
    const unsigned count = sizeof(tests) / sizeof(tests[0]);
    const uint32_t free_before = pmm_get_free_frames();
    const uint32_t used_before = pmm_get_used_frames();
    printk("[HEAP TEST] Starting integration tests\n");
    for (unsigned i = 0; i < count; ++i) {
        current_test = tests[i].name;
        if (!tests[i].run()) {
            return false;
        }
        CHECK(heap_test_is_empty());
        void *p = kmalloc(MAX_PAYLOAD);
        CHECK((uintptr_t)p == FIRST_PAYLOAD);
        kfree(p);
        CHECK(heap_test_is_empty());
        CHECK(pmm_get_free_frames() == free_before);
        CHECK(pmm_get_used_frames() == used_before);
        printk("[HEAP TEST] %u. %s: PASS\n", i + 1, current_test);
    }
    printk("[HEAP TEST] Passed: %u/%u\n", count, count);
    printk("[HEAP TEST] Frame leak: %u\n", free_before - pmm_get_free_frames());
    printk("[HEAP TEST] SUCCESS\n");
    return true;
}
