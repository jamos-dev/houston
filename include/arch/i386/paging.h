/* Houston - i386 two-level paging with 4 KiB pages */

#ifndef HOUSTON_PAGING_H
#define HOUSTON_PAGING_H

#include <stdint.h>
#include "kernel/memory/pmm.h"

#define PAGING_PAGE_SIZE          PMM_PAGE_SIZE
#define PAGING_DIRECTORY_ENTRIES  1024u
#define PAGING_TABLE_ENTRIES      1024u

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

/* NASM, cdecl. The directory must map the running code and stack. */
extern void paging_enable(uint32_t directory_phys);

extern uint32_t paging_read_cr2(void);

/* Call once after PMM initialization to set up and enable paging. */
void paging_init(void);

#endif /* HOUSTON_PAGING_H */
