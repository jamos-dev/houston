/* Houston - Multiboot memory map parser for PMM */

#include "memory/multiboot_memory.h"
#include "memory/pmm.h"
#include "../multiboot.h"

#include <stdint.h>

int pmm_mmap_parse(uint32_t mmap_addr, uint32_t mmap_length,
                   struct pmm_range *available, uint32_t *avail_count,
                   struct pmm_range *reserved, uint32_t *reserved_count)
{
    const struct multiboot_mmap_entry *entry;
    const uint8_t *mmap_start;
    const uint8_t *mmap_end;
    uint64_t base;
    uint64_t end;

    if (mmap_addr == 0 || mmap_length == 0) {
        return -1;
    }

    mmap_start = (const uint8_t *)(uintptr_t)mmap_addr;
    mmap_end = mmap_start + mmap_length;

    *avail_count = 0;
    *reserved_count = 0;

    entry = (const struct multiboot_mmap_entry *)mmap_start;

    while ((const uint8_t *)entry + sizeof(uint32_t) < mmap_end) {
        uint32_t entry_size = entry->size;

        /* Validate entry size */
        if (entry_size == 0 || entry_size < 20) {
            break;
        }

        /* Check full entry fits within buffer */
        if ((const uint8_t *)entry + sizeof(uint32_t) + entry_size > mmap_end) {
            break;
        }

        /* Compute range using uint64_t to avoid overflow */
        base = entry->addr;
        end = base + entry->len;

        /* Skip ranges entirely above 4 GiB */
        if (base >= PMM_MAX_PHYS_ADDR) {
            entry = (const struct multiboot_mmap_entry *)
                ((const uint8_t *)entry + sizeof(uint32_t) + entry_size);
            continue;
        }

        /* Cut to 4 GiB boundary */
        if (end > PMM_MAX_PHYS_ADDR) {
            end = PMM_MAX_PHYS_ADDR;
        }

        /* Only add non-empty ranges */
        if (base < end) {
            if (entry->type == MULTIBOOT_MEMORY_AVAILABLE) {
                if (*avail_count < PMM_MAX_RANGES) {
                    available[*avail_count].base = base;
                    available[*avail_count].end = end;
                    (*avail_count)++;
                }
            } else {
                if (*reserved_count < PMM_MAX_RANGES) {
                    reserved[*reserved_count].base = base;
                    reserved[*reserved_count].end = end;
                    (*reserved_count)++;
                }
            }
        }

        /* Advance to next entry: skip 'size' field (4 bytes) + entry->size */
        entry = (const struct multiboot_mmap_entry *)
            ((const uint8_t *)entry + sizeof(uint32_t) + entry_size);
    }

    return 0;
}
