/* Houston - Initial user stack integration tests */

#include "kernel/tests/user_stack_test.h"
#include "kernel/memory/user_stack.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

#define CHECK(expr) do { if (!(expr)) { \
    printk("[STACK TEST] FAIL: %s\n", #expr); return false; \
} } while (0)

/* GNU ld --wrap redirects external calls in the VMM test ELF only.
 * Zero countdowns leave earlier VMM tests and heap initialization unchanged. */
extern uint32_t __real_pmm_alloc_frame(void);
extern bool __real_vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags);

static unsigned fail_alloc;
static unsigned fail_map;
static bool seed_pages;

uint32_t __wrap_pmm_alloc_frame(void)
{
    if (fail_alloc && --fail_alloc == 0) {
        return PMM_INVALID_FRAME;
    }
    return __real_pmm_alloc_frame();
}

bool __wrap_vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags)
{
    if (fail_map && --fail_map == 0) {
        return false;
    }
    bool mapped = __real_vmm_map_page(virt, phys, flags);
    if (mapped && seed_pages && virt >= USER_STACK_BOTTOM && virt < USER_STACK_TOP) {
        memset((void *)(uintptr_t)virt, 0xA5, PAGING_PAGE_SIZE);
    }
    return mapped;
}

static bool check_rollback(unsigned alloc, unsigned map)
{
    uint32_t used = pmm_get_used_frames();
    uint32_t free = pmm_get_free_frames();
    fail_alloc = alloc;
    fail_map = map;
    CHECK(!user_stack_init());
    CHECK(!fail_alloc && !fail_map);
    CHECK(paging_get_directory()->entries[paging_directory_index(USER_STACK_BOTTOM)] == 0);
    CHECK(pmm_get_used_frames() == used && pmm_get_free_frames() == free);
    return true;
}

static bool check_mapping(void)
{
    const uint32_t index = paging_directory_index(USER_STACK_BOTTOM);
    const uint32_t mask = PAGING_PRESENT | PAGING_WRITABLE | PAGING_USER;
    pde_t pde = paging_get_directory()->entries[index];
    CHECK((pde & (mask | PAGING_PDE_PS)) == mask);
    volatile page_table_t *table = paging_get_table(index);
    CHECK(table != NULL);
    uint32_t phys;
    CHECK(table->entries[paging_table_index(USER_STACK_GUARD)] == 0);
    CHECK(!vmm_translate(USER_STACK_BOTTOM - 1, &phys));
    uint32_t frames[2];
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t addr = USER_STACK_BOTTOM + i * PAGING_PAGE_SIZE;
        pte_t pte = table->entries[paging_table_index(addr)];
        CHECK((pte & mask) == mask);
        CHECK(vmm_translate(addr, &frames[i]));
        CHECK(frames[i] == paging_entry_address(pte));
        CHECK(frames[i] != paging_entry_address(pde));
    }
    CHECK(frames[0] != frames[1]);
    CHECK(vmm_translate(USER_STACK_TOP - 1, &phys));
    CHECK(phys == frames[1] + PAGING_PAGE_SIZE - 1);
    return true;
}

static bool check_contents(void)
{
    volatile uint8_t *stack = (volatile uint8_t *)(uintptr_t)USER_STACK_BOTTOM;
    for (uint32_t i = 0; i < USER_STACK_SIZE; ++i) {
        CHECK(stack[i] == 0);
    }

    /* Cross the page boundary without an unaligned C word access. */
    const uint8_t pattern[] = {0x12, 0x34, 0x56, 0x78};
    stack[0] = 0xAB;
    stack[USER_STACK_SIZE - 1] = 0xCD;
    memcpy((void *)(uintptr_t)(USER_STACK_BOTTOM + PAGING_PAGE_SIZE - 2),
           pattern, sizeof(pattern));
    CHECK(!user_stack_init());
    CHECK(stack[0] == 0xAB && stack[USER_STACK_SIZE - 1] == 0xCD);
    for (unsigned i = 0; i < sizeof(pattern); ++i) {
        CHECK(stack[PAGING_PAGE_SIZE - 2 + i] == pattern[i]);
    }
    memset((void *)(uintptr_t)USER_STACK_BOTTOM, 0, USER_STACK_SIZE);
    return true;
}

bool user_stack_run_tests(void)
{
    volatile page_directory_t *dir = paging_get_directory();
    const uint32_t heap = paging_directory_index(HEAP_BASE);
    const uint32_t mask = ~(PAGING_ACCESSED | PAGING_DIRTY);
    pde_t identity = dir->entries[0];
    pde_t recursive = dir->entries[PAGING_RECURSIVE_INDEX];
    pde_t heap_pde = dir->entries[heap];
    CHECK(USER_STACK_TOP == HEAP_BASE && USER_STACK_TOP % 16 == 0);
    CHECK(USER_STACK_SIZE == 8192 && USER_STACK_PAGES == 2);
    CHECK(USER_STACK_GUARD + PAGING_PAGE_SIZE == USER_STACK_BOTTOM);
    CHECK(dir->entries[paging_directory_index(USER_STACK_BOTTOM)] == 0);

    /* Allocation order: first data frame, page table, second data frame. */
    for (unsigned i = 1; i <= 3; ++i) {
        CHECK(check_rollback(i, 0));
    }
    for (unsigned i = 1; i <= 2; ++i) {
        CHECK(check_rollback(0, i));
    }
    printk("[STACK TEST] Rollback: 5/5\n");

    uint32_t used = pmm_get_used_frames();
    uint32_t free = pmm_get_free_frames();
    seed_pages = true;
    CHECK(user_stack_init());
    seed_pages = false;
    CHECK(check_mapping());
    CHECK(check_contents());
    CHECK(pmm_get_used_frames() == used + 3 && pmm_get_free_frames() == free - 3);
    CHECK(!((identity | recursive | heap_pde) & PAGING_USER));
    CHECK((dir->entries[0] & mask) == (identity & mask));
    CHECK((dir->entries[heap] & mask) == (heap_pde & mask));
    CHECK((dir->entries[PAGING_RECURSIVE_INDEX] & mask) == (recursive & mask));
    heap_stats_t stats;
    CHECK(heap_get_stats(&stats) && stats.used_bytes == 0 && stats.free_block_count == 1);
    printk("[STACK TEST] SUCCESS\n");
    return true;
}
