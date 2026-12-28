#include "kernel/tests/vmm_test.h"
#include "arch/i386/paging.h"
#include "kernel/console/printk.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"

#define TABLE_SPAN (PAGING_TABLE_ENTRIES * PAGING_PAGE_SIZE)
#define FIRST_PAGE TABLE_SPAN

struct frame_stats {
    uint32_t free;
    uint32_t used;
};

static struct frame_stats initial;
static struct frame_stats before;
static pde_t identity_pde;
static pde_t recursive_pde;
static uint32_t iteration;

/* Stop at the first failed operation. Resource ownership may now be unknown. */
static bool fail(const char *reason)
{
    printk("FAIL\n");
    if (iteration != 0) {
        printk("[VMM TEST] Iteration: %u\n", iteration);
    }
    printk("[VMM TEST] Reason: %s\n", reason);
    return false;
}

#define CHECK(condition) do { if (!(condition)) return fail(#condition); } while (0)

static struct frame_stats snapshot(void)
{
    return (struct frame_stats){pmm_get_free_frames(), pmm_get_used_frames()};
}

static bool frame_cost(uint32_t count)
{
    return pmm_get_free_frames() + count == before.free &&
           pmm_get_used_frames() == before.used + count;
}

static bool translates(uint32_t virt, uint32_t frame)
{
    uint32_t phys;
    return vmm_translate(virt, &phys) && phys == frame;
}

static bool absent(uint32_t virt)
{
    uint32_t phys;
    return !vmm_translate(virt, &phys);
}

static volatile uint32_t *page(uint32_t virt)
{
    return (volatile uint32_t *)(uintptr_t)virt;
}

static bool lifecycle(uint32_t virt, uint32_t value)
{
    uint32_t frame = pmm_alloc_frame();
    CHECK(frame != PMM_INVALID_FRAME);
    CHECK(vmm_map_page(virt, frame, PAGING_WRITABLE));
    CHECK(frame_cost(2));
    CHECK(translates(virt, frame));
    *page(virt) = value;
    CHECK(*page(virt) == value);
    CHECK(vmm_unmap_page(virt));
    CHECK(absent(virt));
    CHECK(frame_cost(2));
    CHECK(paging_release_empty_table(paging_directory_index(virt)));
    CHECK(frame_cost(1));
    CHECK(pmm_free_frame(frame));
    CHECK(frame_cost(0));
    return true;
}

static bool test_basic_lifecycle(void)
{
    return lifecycle(FIRST_PAGE, 0x12345678u);
}

/* Read back only after all writes so aliases cannot hide behind a fresh write. */
static bool map_pages(const uint32_t *addresses, uint32_t *frames, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        frames[i] = pmm_alloc_frame();
        CHECK(frames[i] != PMM_INVALID_FRAME);
        CHECK(vmm_map_page(addresses[i], frames[i], PAGING_WRITABLE));
        CHECK(translates(addresses[i], frames[i]));
        *page(addresses[i]) = addresses[i];
    }
    return true;
}

static bool verify_pages(const uint32_t *addresses, const uint32_t *frames, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        CHECK(translates(addresses[i], frames[i]));
        CHECK(*page(addresses[i]) == addresses[i]);
    }
    return true;
}

static bool test_multiple_pages(void)
{
    uint32_t addresses[16], frames[16];
    for (uint32_t i = 0; i < 16; ++i) {
        addresses[i] = FIRST_PAGE + i * PAGING_PAGE_SIZE;
    }
    if (!map_pages(addresses, frames, 16)) {
        return false;
    }
    CHECK(frame_cost(17));
    CHECK(!paging_release_empty_table(1));
    CHECK(frame_cost(17));
    if (!verify_pages(addresses, frames, 16)) {
        return false;
    }

    for (uint32_t i = 16; i > 0; --i) {
        CHECK(vmm_unmap_page(addresses[i - 1]));
    }
    CHECK(paging_release_empty_table(1));
    for (uint32_t i = 0; i < 16; ++i) {
        CHECK(pmm_free_frame(frames[i]));
    }
    return true;
}

static bool test_table_boundary(void)
{
    const uint32_t addresses[] = {0x007FE000, 0x007FF000, 0x00800000, 0x00801000};
    uint32_t frames[4];
    if (!map_pages(addresses, frames, 4)) {
        return false;
    }
    CHECK(frame_cost(6));
    CHECK(paging_get_table(1) && paging_get_table(2));
    if (!verify_pages(addresses, frames, 4)) {
        return false;
    }

    CHECK(vmm_unmap_page(addresses[0]));
    CHECK(vmm_unmap_page(addresses[1]));
    CHECK(paging_release_empty_table(1));
    CHECK(frame_cost(5));
    if (!verify_pages(addresses + 2, frames + 2, 2)) {
        return false;
    }
    CHECK(vmm_unmap_page(addresses[2]));
    CHECK(vmm_unmap_page(addresses[3]));
    CHECK(paging_release_empty_table(2));
    for (uint32_t i = 0; i < 4; ++i) {
        CHECK(pmm_free_frame(frames[i]));
    }
    return true;
}

static bool test_sparse_mappings(void)
{
    const uint32_t addresses[] = {
        0x00400000, 0x00800000, 0x04000000, 0x10000000,
        0x40000000, 0x80000000, 0xC0000000, 0xFFBFF000
    };
    const uint32_t order[] = {3, 7, 1, 5, 0, 6, 2, 4};
    uint32_t frames[8];
    if (!map_pages(addresses, frames, 8)) {
        return false;
    }
    CHECK(frame_cost(16));
    if (!verify_pages(addresses, frames, 8)) {
        return false;
    }
    for (uint32_t i = 0; i < 8; ++i) {
        uint32_t j = order[i];
        CHECK(vmm_unmap_page(addresses[j]));
        CHECK(paging_release_empty_table(paging_directory_index(addresses[j])));
        CHECK(pmm_free_frame(frames[j]));
    }
    return true;
}

static bool test_shared_frame(void)
{
    uint32_t frame = pmm_alloc_frame();
    CHECK(frame != PMM_INVALID_FRAME);
    for (uint32_t i = 1; i <= 3; ++i) {
        CHECK(paging_create_table(i, false) != NULL);
        CHECK(vmm_map_page(i * TABLE_SPAN, frame, PAGING_WRITABLE));
    }
    CHECK(frame_cost(4));
    CHECK(translates(FIRST_PAGE, frame));
    *page(FIRST_PAGE) = 0xABCDEF01u;
    for (uint32_t i = 1; i <= 3; ++i) {
        for (uint32_t j = i; j <= 3; ++j) {
            CHECK(translates(j * TABLE_SPAN, frame));
            CHECK(*page(j * TABLE_SPAN) == 0xABCDEF01u);
        }
        CHECK(vmm_unmap_page(i * TABLE_SPAN));
        CHECK(paging_release_empty_table(i));
        CHECK(frame_cost(4 - i));
    }
    CHECK(pmm_free_frame(frame));
    return true;
}

static bool test_repeated_lifecycle(void)
{
    for (iteration = 1; iteration <= 256; ++iteration) {
        if (!lifecycle(FIRST_PAGE, iteration)) {
            return false;
        }
    }
    return true;
}

static bool test_repeated_tables(void)
{
    for (iteration = 1; iteration <= 64; ++iteration) {
        if (!lifecycle(iteration * TABLE_SPAN, iteration)) {
            return false;
        }
    }
    return true;
}

static bool test_user_pages(void)
{
    const uint32_t last = PAGING_USER_END - PAGING_PAGE_SIZE;
    const uint32_t prev = last - PAGING_PAGE_SIZE;
    const uint32_t index = paging_directory_index(last);
    const uint32_t rw = PAGING_USER | PAGING_WRITABLE;
    const uint32_t mask = ~(PAGING_ACCESSED | PAGING_DIRTY);
    volatile page_directory_t *dir = paging_get_directory();
    uint32_t a = pmm_alloc_frame();
    uint32_t b = pmm_alloc_frame();
    CHECK(a != PMM_INVALID_FRAME && b != PMM_INVALID_FRAME && a != b);

    CHECK(!vmm_map_page(FIRST_PAGE - PAGING_PAGE_SIZE, a, rw));
    CHECK(!vmm_map_page(PAGING_USER_END, a, rw));
    CHECK(!vmm_map_page(PAGING_RECURSIVE_TABLES_BASE, a, rw));
    CHECK(!paging_create_table(index + 1, true));
    CHECK(!vmm_map_page(last, a, rw | PAGING_PRESENT));
    CHECK(!vmm_map_page(last + 1, a, rw));
    CHECK(!vmm_map_page(last, a + 1, rw));
    CHECK(frame_cost(2));

    /* A read-only first mapping must allow a writable neighbor. */
    CHECK(vmm_map_page(last, a, PAGING_USER));
    CHECK(!vmm_map_page(prev, b, PAGING_WRITABLE));
    CHECK(!vmm_map_page(last, b, rw));
    CHECK(vmm_map_page(prev, b, rw));
    CHECK(frame_cost(3));
    volatile page_table_t *table = paging_get_table(index);
    CHECK(table != NULL);
    CHECK((dir->entries[index] & (PAGING_OFFSET_MASK & mask)) == (PAGING_PRESENT | rw));
    CHECK((table->entries[paging_table_index(last)] & mask) == (a | PAGING_PRESENT | PAGING_USER));
    CHECK((table->entries[paging_table_index(prev)] & mask) == (b | PAGING_PRESENT | rw));
    CHECK(!(dir->entries[PAGING_RECURSIVE_INDEX] & PAGING_USER));
    CHECK(translates(last + 1, a + 1));
    *page(prev) = 42;
    CHECK(*page(prev) == 42);
    CHECK(vmm_unmap_page(last) && absent(last));
    CHECK(!vmm_unmap_page(last));
    CHECK(!paging_release_empty_table(index));
    CHECK(vmm_unmap_page(prev) && absent(prev));
    CHECK(paging_release_empty_table(index));
    CHECK(frame_cost(2));

    /* Reject a user mapping in an existing supervisor table. */
    CHECK(vmm_map_page(FIRST_PAGE, a, 0));
    CHECK(!vmm_map_page(FIRST_PAGE + PAGING_PAGE_SIZE, b, rw));
    CHECK(!(dir->entries[1] & PAGING_USER));
    CHECK(translates(FIRST_PAGE, a));
    CHECK(vmm_unmap_page(FIRST_PAGE));
    CHECK(paging_release_empty_table(1));
    CHECK(vmm_map_page(FIRST_PAGE, b, rw));
    CHECK(vmm_unmap_page(FIRST_PAGE));
    CHECK(paging_release_empty_table(1));
    CHECK(pmm_free_frame(a));
    CHECK(pmm_free_frame(b));
    return true;
}

static bool test_paging_integrity(void)
{
    volatile page_directory_t *dir = paging_get_directory();
    const uint32_t mask = ~(PAGING_ACCESSED | PAGING_DIRTY);
    CHECK(dir->entries[0] & PAGING_PRESENT);
    CHECK(dir->entries[PAGING_RECURSIVE_INDEX] & PAGING_PRESENT);
    CHECK((dir->entries[0] & mask) == (identity_pde & mask));
    CHECK((dir->entries[PAGING_RECURSIVE_INDEX] & mask) == (recursive_pde & mask));
    for (uint32_t i = 1; i < PAGING_RECURSIVE_INDEX; ++i) {
        CHECK(dir->entries[i] == 0);
    }
    CHECK(translates(0, 0));
    CHECK(translates(0x00100000, 0x00100000));
    CHECK(translates(FIRST_PAGE - 1, FIRST_PAGE - 1));
    CHECK(translates(PAGING_RECURSIVE_TABLES_BASE, paging_entry_address(identity_pde)));
    CHECK(translates(PAGING_RECURSIVE_DIR_ADDR, paging_entry_address(recursive_pde)));
    CHECK(pmm_get_free_frames() == initial.free);
    CHECK(pmm_get_used_frames() == initial.used);
    return true;
}

bool vmm_run_tests(void)
{
    static const struct {
        const char *name;
        bool (*run)(void);
    } tests[] = {
        {"Basic lifecycle", test_basic_lifecycle},
        {"Multiple pages", test_multiple_pages},
        {"Table boundary", test_table_boundary},
        {"Sparse mappings", test_sparse_mappings},
        {"Shared frame", test_shared_frame},
        {"Repeated lifecycle", test_repeated_lifecycle},
        {"Repeated tables", test_repeated_tables},
        {"User pages", test_user_pages},
        {"Paging integrity", test_paging_integrity}
    };
    const uint32_t count = sizeof(tests) / sizeof(tests[0]);
    initial = snapshot();
    identity_pde = paging_get_directory()->entries[0];
    recursive_pde = paging_get_directory()->entries[PAGING_RECURSIVE_INDEX];
    printk("[VMM TEST] Starting integration tests\n");
    printk("[VMM TEST] Before: free=%u used=%u\n", initial.free, initial.used);
    for (uint32_t i = 0; i < count; ++i) {
        before = snapshot();
        iteration = 0;
        printk("[VMM TEST] %u. %s: ", i + 1, tests[i].name);
        if (!tests[i].run()) {
            return false;
        }
        if (iteration) {
            printk("%u iterations, ", iteration - 1);
            iteration = 0;
        }
        CHECK(frame_cost(0));
        printk("PASS\n");
    }
    struct frame_stats final = snapshot();
    printk("[VMM TEST] After: free=%u used=%u\n", final.free, final.used);
    printk("[VMM TEST] Passed: %u/%u\n", count, count);
    printk("[VMM TEST] Frame leak: %u\n", initial.free - final.free);
    printk("[VMM TEST] SUCCESS\n");
    return true;
}
