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

int pmm_mmap_parse(uint32_t mmap_addr, uint32_t mmap_length,
                   struct pmm_range *available, uint32_t *avail_count,
                   struct pmm_range *reserved, uint32_t *reserved_count);

#endif /* HOUSTON_MULTIBOOT_MEMORY_H */
