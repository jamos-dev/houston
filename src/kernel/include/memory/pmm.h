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

/*
 * Initialize the Physical Memory Manager.
 *
 * Reads the Multiboot memory map from the MBI structure,
 * initializes the bitmap allocator, and reserves all known
 * used areas (kernel, MBI, modules, etc.).
 *
 * Returns true on success, false on failure.
 *
 * NOTE: Not SMP-safe. Safe only in single-CPU, pre-interrupt context.
 */
bool pmm_init(uint32_t multiboot_magic, uint32_t mbi_phys_addr);

/*
 * Allocate a single physical frame (4 KiB page).
 *
 * Returns the physical address of the allocated frame,
 * or PMM_INVALID_FRAME if no free frames are available.
 */
uint32_t pmm_alloc_frame(void);

/*
 * Free a previously allocated physical frame.
 *
 * Returns true on success, false if the address is invalid,
 * not allocated, or reserved.
 */
bool pmm_free_frame(uint32_t physical_address);

/*
 * Reserve a physical region. All frames overlapping [start, start+length)
 * are marked as reserved. Cannot be freed via pmm_free_frame().
 *
 * Returns true on success, false on invalid input.
 */
bool pmm_reserve_region(uint64_t start, uint64_t length);

/* --- Statistics --- */

uint32_t pmm_get_total_frames(void);
uint32_t pmm_get_used_frames(void);
uint32_t pmm_get_free_frames(void);

#endif /* HOUSTON_PMM_H */
