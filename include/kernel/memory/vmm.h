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

#endif /* HOUSTON_VMM_H */
