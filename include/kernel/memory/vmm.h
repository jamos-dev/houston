/* Houston - Virtual Memory Manager */

#ifndef HOUSTON_VMM_H
#define HOUSTON_VMM_H

#include <stdbool.h>
#include <stdint.h>

/* Requires active recursive paging. Checks presence only.
 * On success, *phys includes the page offset and may be zero.
 * On failure, returns false and leaves the output unchanged.
 */
bool vmm_translate(uint32_t virt, uint32_t *phys);

/* Map one aligned page after recursive paging is active. Only PAGING_USER
 * and PAGING_WRITABLE are optional. User pages must be below PAGING_USER_END.
 * Never replace mappings or mix user and supervisor pages in one table.
 * The caller owns the data frame and must ensure it is safe to expose.
 * Paging may allocate a table.
 */
bool vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags);

/* Unmap one aligned page outside identity and recursive mappings.
 * Requires active recursive paging. Returns false if invalid or absent.
 * The caller retains the data frame. Paging retains even empty tables.
 */
bool vmm_unmap_page(uint32_t virt);

#endif /* HOUSTON_VMM_H */
