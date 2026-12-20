/* Houston - Multiboot memory map parser for PMM */

#include "kernel/memory/multiboot_memory.h"
#include "kernel/memory/pmm.h"
#include "kernel/boot/multiboot.h"

#include <stdint.h>

int pmm_mmap_parse(uint32_t mmap_addr, uint32_t mmap_length,
                   struct pmm_range *available, uint32_t *avail_count,
                   struct pmm_range *reserved, uint32_t *reserved_count)
{
    uint64_t cursor = mmap_addr;
    uint64_t limit = cursor + mmap_length;

    if (!mmap_addr || !mmap_length || limit > PMM_MAX_PHYS_ADDR) {
        return -1;
    }

    *avail_count = 0;
    *reserved_count = 0;

    while (cursor < limit) {
        const struct multiboot_mmap_entry *entry =
            (const struct multiboot_mmap_entry *)(uintptr_t)cursor;
        struct pmm_range *range;

        /* The size field excludes itself. Reject incomplete maps. */
        if (limit - cursor < sizeof(*entry) ||
            entry->size < sizeof(*entry) - sizeof(entry->size) ||
            entry->size > limit - cursor - sizeof(entry->size)) {
            return -1;
        }
        cursor += sizeof(entry->size) + entry->size;

        uint64_t base = entry->addr;
        uint64_t length = entry->len;
        if (!length || base >= PMM_MAX_PHYS_ADDR) {
            continue;
        }
        if (length > PMM_MAX_PHYS_ADDR - base) {
            length = PMM_MAX_PHYS_ADDR - base;
        }

        if (entry->type == MULTIBOOT_MEMORY_AVAILABLE) {
            if (*avail_count >= PMM_MAX_RANGES) {
                return -1;
            }
            range = &available[(*avail_count)++];
        } else {
            if (*reserved_count >= PMM_MAX_RANGES) {
                return -1;
            }
            range = &reserved[(*reserved_count)++];
        }
        range->base = base;
        range->end = base + length;
    }

    return 0;
}
