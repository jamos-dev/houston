/* Houston - Multiboot memory map parser for PMM */

#ifndef HOUSTON_MULTIBOOT_MEMORY_H
#define HOUSTON_MULTIBOOT_MEMORY_H

#include <stdint.h>

/* Represents a physical memory range [base, end) */
struct pmm_range {
    uint64_t base;
    uint64_t end;
};

/* Maximum number of ranges we need to track */
#define PMM_MAX_RANGES 64

/*
 * Parse the Multiboot memory map and populate available and reserved ranges.
 * Only type==1 (MULTIBOOT_MEMORY_AVAILABLE) goes into available[].
 * All other types go into reserved[].
 *
 * Returns 0 on success, -1 on error (invalid mmap, buffer overflow).
 */
int pmm_mmap_parse(uint32_t mmap_addr, uint32_t mmap_length,
                   struct pmm_range *available, uint32_t *avail_count,
                   struct pmm_range *reserved, uint32_t *reserved_count);

#endif /* HOUSTON_MULTIBOOT_MEMORY_H */
