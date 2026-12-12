/* Houston - Physical Memory Manager (PMM) public API */

#ifndef HOUSTON_PMM_H
#define HOUSTON_PMM_H

#include <stdint.h>
#include <stdbool.h>

#define PMM_PAGE_SIZE       4096u
#define PMM_MAX_PHYS_ADDR   0x100000000ULL
#define PMM_MAX_FRAMES      (PMM_MAX_PHYS_ADDR / PMM_PAGE_SIZE)
#define PMM_BITMAP_SIZE     (PMM_MAX_FRAMES / 8)
#define PMM_INVALID_FRAME   0xFFFFFFFFu

bool pmm_init(uint32_t multiboot_magic, uint32_t mbi_phys_addr);
uint32_t pmm_alloc_frame(void);
bool pmm_free_frame(uint32_t physical_address);
bool pmm_reserve_region(uint64_t start, uint64_t length);

uint32_t pmm_get_total_frames(void);
uint32_t pmm_get_used_frames(void);
uint32_t pmm_get_free_frames(void);

#endif /* HOUSTON_PMM_H */
