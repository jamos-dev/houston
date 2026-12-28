/* Houston - Kernel heap */

#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "arch/i386/paging.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"

_Static_assert(HEAP_BASE >= PAGING_USER_END, "Heap overlaps user range");
_Static_assert(HEAP_BASE % (PAGING_TABLE_ENTRIES * PAGING_PAGE_SIZE) == 0,
               "Heap must start at a page table boundary");
_Static_assert(HEAP_PAGE_COUNT > 0 && HEAP_PAGE_COUNT <= PAGING_TABLE_ENTRIES,
               "Initial heap must fit in one page table");

#define HEAP_SIZE (HEAP_PAGE_COUNT * PAGING_PAGE_SIZE)
#define HEAP_ALIGNMENT 8u

static bool heap_ready;

typedef struct {
    uint32_t size; /* Total bytes including this header */
    uint32_t is_free;
} heap_block_t;

_Static_assert(sizeof(heap_block_t) == HEAP_ALIGNMENT, "Invalid heap header size");

/* Reject oversized requests before adding padding or the header. */
static size_t block_size(size_t payload)
{
    if (payload == 0 || payload > HEAP_SIZE - sizeof(heap_block_t)) {
        return 0;
    }
    size_t mask = HEAP_ALIGNMENT - 1;
    return ((payload + mask) & ~mask) + sizeof(heap_block_t);
}

static bool heap_error(const char *reason, uintptr_t address)
{
    printk("[HEAP] %s at %p\n", reason, (void *)address);
    return false;
}

/* Requires the entire heap region to be mapped. */
static bool heap_validate(void)
{
    const size_t minimum = block_size(1);
    size_t offset = 0;
    bool previous_free = false;

    while (offset < HEAP_SIZE) {
        uintptr_t address = HEAP_BASE + offset;
        size_t remaining = HEAP_SIZE - offset;
        if (remaining < minimum) {
            return heap_error("Incomplete block", address);
        }
        if (address % HEAP_ALIGNMENT != 0) {
            return heap_error("Misaligned header", address);
        }

        const heap_block_t *block = (const heap_block_t *)address;
        if (block->size < minimum) {
            return heap_error("Block too small", address);
        }
        /* Bound the size before advancing, even for a corrupt UINT32_MAX. */
        if (block->size > remaining) {
            return heap_error("Block exceeds heap", address);
        }
        if (block->size % HEAP_ALIGNMENT != 0) {
            return heap_error("Misaligned block size", address);
        }
        if (block->is_free > 1) {
            return heap_error("Invalid free flag", address);
        }
        if (previous_free && block->is_free) {
            return heap_error("Adjacent free blocks", address);
        }
        previous_free = block->is_free;
        offset += block->size;
    }
    return offset == HEAP_SIZE;
}

bool heap_get_stats(heap_stats_t *stats)
{
    if (stats == NULL || !heap_ready || !heap_validate()) {
        return false;
    }

    heap_stats_t result = { .total_bytes = HEAP_SIZE };
    size_t offset = 0;
    while (offset < HEAP_SIZE) {
        const heap_block_t *block = (const heap_block_t *)(HEAP_BASE + offset);
        size_t payload = block->size - sizeof(*block);
        ++result.block_count;
        result.metadata_bytes += sizeof(*block);
        if (block->is_free) {
            ++result.free_block_count;
            result.free_bytes += payload;
        } else {
            result.used_bytes += payload;
        }
        offset += block->size;
    }

    *stats = result;
    return true;
}

#ifdef HEAP_TESTS
bool heap_test_is_empty(void)
{
    const heap_block_t *first = (const heap_block_t *)HEAP_BASE;
    return heap_ready && heap_validate() && first->is_free && first->size == HEAP_SIZE;
}
#endif

static bool rollback_pages(uint32_t end)
{
    while (end > HEAP_BASE) {
        uint32_t frame;
        end -= PAGING_PAGE_SIZE;
        if (!vmm_translate(end, &frame) || !vmm_unmap_page(end) ||
            !pmm_free_frame(frame)) {
            return false;
        }
    }

    /* The slot was empty on entry. Only this initialization can own it. */
    uint32_t index = paging_directory_index(HEAP_BASE);
    return paging_get_directory()->entries[index] == 0 ||
           paging_release_empty_table(index);
}

bool heap_init(void)
{
    uint32_t index = paging_directory_index(HEAP_BASE);
    if (paging_get_directory()->entries[index] != 0) {
        printk("[HEAP] Directory slot already in use\n");
        return false;
    }

    uint32_t address = HEAP_BASE;
    for (uint32_t i = 0; i < HEAP_PAGE_COUNT; ++i) {
        uint32_t frame = pmm_alloc_frame();
        if (frame == PMM_INVALID_FRAME) {
            printk("[HEAP] Allocation failed at page %u\n", i);
            goto rollback;
        }
        if (!vmm_map_page(address, frame, PAGING_WRITABLE)) {
            printk("[HEAP] Mapping failed at page %u\n", i);
            if (!pmm_free_frame(frame)) {
                goto fatal;
            }
            goto rollback;
        }
        address += PAGING_PAGE_SIZE;
    }

    heap_block_t *first = (heap_block_t *)HEAP_BASE;
    first->size = HEAP_SIZE;
    first->is_free = 1;
    if (!heap_validate()) {
        goto rollback;
    }

    heap_ready = true;
    printk("[HEAP] Mapped %u pages\n", HEAP_PAGE_COUNT);
    return true;

rollback:
    if (rollback_pages(address)) {
        return false;
    }
fatal:
    printk("FATAL: Heap rollback failed\n");
    cpu_halt();
    return false;
}

/* The caller has found a free block large enough for required bytes. */
static void split_block(heap_block_t *block, size_t required)
{
    size_t remaining = block->size - required;
    if (remaining < block_size(1)) {
        return;
    }

    heap_block_t *tail = (heap_block_t *)((uintptr_t)block + required);
    tail->size = remaining;
    tail->is_free = 1;
    block->size = required;
}

void *kmalloc(size_t size)
{
    size_t required = block_size(size);
    if (!heap_ready || required == 0) {
        return NULL;
    }

    /* Check even the blocks after the first fit before changing any header. */
    if (!heap_validate()) {
        return NULL;
    }

    size_t offset = 0;
    while (offset < HEAP_SIZE) {
        heap_block_t *block = (heap_block_t *)(HEAP_BASE + offset);
        if (block->is_free && block->size >= required) {
            split_block(block, required);
            block->is_free = 0;
            return block + 1;
        }
        offset += block->size;
    }
    return NULL;
}

void kfree(void *ptr)
{
    if (ptr == NULL) {
        return;
    }
    if (!heap_ready) {
        printk("[HEAP] kfree before initialization\n");
        return;
    }

    uintptr_t address = (uintptr_t)ptr;
    if (address < HEAP_BASE + sizeof(heap_block_t) ||
        address >= HEAP_BASE + HEAP_SIZE || address % HEAP_ALIGNMENT != 0) {
        printk("[HEAP] Invalid pointer in kfree: %p\n", ptr);
        return;
    }
    if (!heap_validate()) {
        return;
    }

    /* Only headers reached from the heap base are trusted. */
    heap_block_t *previous = NULL;
    size_t offset = 0;
    while (offset < HEAP_SIZE) {
        heap_block_t *block = (heap_block_t *)(HEAP_BASE + offset);
        if (ptr == block + 1) {
            if (block->is_free) {
                printk("[HEAP] Double free: %p\n", ptr);
                return;
            }
            block->is_free = 1;

            /* Merge right first so the left neighbor inherits the full span. */
            size_t next_offset = offset + block->size;
            if (next_offset < HEAP_SIZE) {
                heap_block_t *next = (heap_block_t *)(HEAP_BASE + next_offset);
                if (next->is_free) {
                    block->size += next->size;
                }
            }
            if (previous != NULL && previous->is_free) {
                previous->size += block->size;
            }
            return;
        }
        previous = block;
        offset += block->size;
    }
    printk("[HEAP] Not a block start in kfree: %p\n", ptr);
}
