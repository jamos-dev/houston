#ifndef HOUSTON_HEAP_H
#define HOUSTON_HEAP_H

#include <stdbool.h>
#include <stddef.h>

#define HEAP_BASE 0xC0000000u
#define HEAP_PAGE_COUNT 16u

typedef struct {
    size_t total_bytes;
    size_t used_bytes; /* Allocated payload including padding and unsplit tails. */
    size_t free_bytes; /* Sum of free payloads, excluding headers. */
    size_t metadata_bytes;
    size_t block_count;
    size_t free_block_count;
} heap_stats_t;

/* Map and validate one free block after paging and VMM tests, with IRQs disabled.
 * Returns false on conflict, resource exhaustion or invalid layout.
 */
bool heap_init(void);

/* Read a validated snapshot with IRQs disabled, outside interrupt handlers.
 * Return false for NULL, an uninitialized heap or an invalid layout.
 * On failure the output is unchanged.
 */
bool heap_get_stats(heap_stats_t *stats);

/* Return 8-byte aligned, uninitialized storage or NULL on failure.
 * Zero or oversized requests and detected layout errors leave the heap unchanged.
 * Splits the first fit if the remainder can hold a minimum block.
 * Call with IRQs disabled, outside interrupt handlers.
 */
void *kmalloc(size_t size);

/* Release the exact pointer returned by kmalloc. NULL is a no-op.
 * Invalid pointers and detected layout errors are reported without changing the heap.
 * Adjacent free blocks are merged without moving live allocations.
 * Call with IRQs disabled, outside interrupt handlers.
 */
void kfree(void *ptr);

#ifdef HEAP_TESTS
/* Check the full layout and the single free block expected between tests. */
bool heap_test_is_empty(void);
#endif

#endif
