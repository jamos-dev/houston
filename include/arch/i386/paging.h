/* Houston - i386 two-level paging with 4 KiB pages */

#ifndef HOUSTON_PAGING_H
#define HOUSTON_PAGING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel/memory/pmm.h"

#define PAGING_PAGE_SIZE          PMM_PAGE_SIZE
#define PAGING_DIRECTORY_ENTRIES  1024u
#define PAGING_TABLE_ENTRIES      1024u

/* User mappings end below the kernel heap. */
#define PAGING_USER_START (1u << PAGING_DIRECTORY_SHIFT) /* Skip identity-mapped PDE 0. */
#define PAGING_USER_END 0xC0000000u

/* Reserve the top 4 MiB of virtual space for the active paging structures. */
#define PAGING_RECURSIVE_INDEX       1023u
#define PAGING_RECURSIVE_TABLES_BASE 0xFFC00000u
#define PAGING_RECURSIVE_DIR_ADDR    0xFFFFF000u

#define PAGING_DIRECTORY_SHIFT    22u
#define PAGING_TABLE_SHIFT        12u

#define PAGING_INDEX_MASK         0x000003FFu
#define PAGING_OFFSET_MASK        0x00000FFFu
#define PAGING_ADDRESS_MASK       0xFFFFF000u

#define PAGING_PRESENT            (1u << 0)
#define PAGING_WRITABLE           (1u << 1)
#define PAGING_USER               (1u << 2)
#define PAGING_ACCESSED           (1u << 5)
#define PAGING_DIRTY              (1u << 6)  /* PTE only */
#define PAGING_PDE_PS             (1u << 7)  /* Large page, PDE only */

typedef uint32_t pde_t;
typedef uint32_t pte_t;

/* Both structures must be placed at 4 KiB-aligned physical addresses. */
typedef struct {
    pde_t entries[PAGING_DIRECTORY_ENTRIES];
} page_directory_t;

typedef struct {
    pte_t entries[PAGING_TABLE_ENTRIES];
} page_table_t;

_Static_assert(sizeof(pde_t) == 4, "Invalid PDE size");
_Static_assert(sizeof(pte_t) == 4, "Invalid PTE size");
_Static_assert(sizeof(page_directory_t) == 4096, "Invalid page directory size");
_Static_assert(sizeof(page_table_t) == 4096, "Invalid page table size");

static inline uint32_t paging_directory_index(uint32_t address)
{
    return (address >> PAGING_DIRECTORY_SHIFT) & PAGING_INDEX_MASK;
}

static inline uint32_t paging_table_index(uint32_t address)
{
    return (address >> PAGING_TABLE_SHIFT) & PAGING_INDEX_MASK;
}

static inline uint32_t paging_page_offset(uint32_t address)
{
    return address & PAGING_OFFSET_MASK;
}

static inline uint32_t paging_entry_address(uint32_t entry)
{
    return entry & PAGING_ADDRESS_MASK;
}

/* Both helpers require paging with the recursive entry installed. */
static inline volatile page_directory_t *paging_get_directory(void)
{
    return (volatile page_directory_t *)(uintptr_t)PAGING_RECURSIVE_DIR_ADDR;
}

static inline volatile page_table_t *paging_get_table(uint32_t directory_index)
{
    if (directory_index >= PAGING_DIRECTORY_ENTRIES ||
        directory_index == PAGING_RECURSIVE_INDEX) {
        return NULL;
    }

    pde_t entry = paging_get_directory()->entries[directory_index];
    if (!(entry & PAGING_PRESENT) || (entry & PAGING_PDE_PS)) {
        return NULL;
    }

    uint32_t address = PAGING_RECURSIVE_TABLES_BASE + directory_index * PAGING_PAGE_SIZE;
    return (volatile page_table_t *)(uintptr_t)address;
}

/* NASM, cdecl. The directory must map the running code and stack. */
extern void paging_enable(uint32_t directory_phys);

extern uint32_t paging_read_cr2(void);

/* Reload the current CR3 with paging enabled. */
extern void paging_flush_tlb(void);

/* Requires active recursive paging. Only empty slots 1..1022 are eligible.
 * User tables are restricted to slots below PAGING_USER_END.
 * Returns the new zeroed table or NULL. Paging owns the allocated frame.
 */
volatile page_table_t *paging_create_table(uint32_t directory_index, bool user);

/* Requires active recursive paging. Release a table created by
 * paging_create_table() at index 1..1022 only if all entries are zero.
 * On success Paging returns the frame to PMM and table pointers expire.
 * Returns false if validation or frame release fails.
 */
bool paging_release_empty_table(uint32_t directory_index);

/* Check a nonempty range in the active address space. */
bool paging_user_readable(uint32_t address, uint32_t length);

/* Call once after PMM initialization to set up and enable paging. */
void paging_init(void);

#endif /* HOUSTON_PAGING_H */
