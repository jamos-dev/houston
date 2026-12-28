/* Houston - Virtual Memory Manager */

#include "kernel/memory/vmm.h"
#include "arch/i386/paging.h"

bool vmm_translate(uint32_t virt, uint32_t *phys)
{
    if (phys == NULL) {
        return false;
    }

    uint32_t directory_index = paging_directory_index(virt);
    uint32_t table_index = paging_table_index(virt);
    uint32_t offset = paging_page_offset(virt);
    volatile page_directory_t *directory = paging_get_directory();
    pde_t pde = directory->entries[directory_index];

    if (!(pde & PAGING_PRESENT) || (pde & PAGING_PDE_PS)) {
        return false;
    }

    pte_t entry;
    if (directory_index == PAGING_RECURSIVE_INDEX) {
        /* The directory itself serves as the second-level table. */
        entry = directory->entries[table_index];
    } else {
        volatile page_table_t *table = paging_get_table(directory_index);
        if (table == NULL) {
            return false;
        }
        entry = table->entries[table_index];
    }

    if (!(entry & PAGING_PRESENT)) {
        return false;
    }

    *phys = paging_entry_address(entry) + offset;
    return true;
}

bool vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags)
{
    const uint32_t identity_end = PAGING_TABLE_ENTRIES * PAGING_PAGE_SIZE;
    if (virt < identity_end || virt >= PAGING_RECURSIVE_TABLES_BASE) {
        return false;
    }
    if (paging_page_offset(virt) || paging_page_offset(phys)) {
        return false;
    }
    bool user = (flags & PAGING_USER) != 0;
    if ((flags & ~(PAGING_WRITABLE | PAGING_USER)) || (user && virt >= PAGING_USER_END)) {
        return false;
    }

    uint32_t directory_index = paging_directory_index(virt);
    uint32_t table_index = paging_table_index(virt);
    volatile page_directory_t *directory = paging_get_directory();
    pde_t pde = directory->entries[directory_index];
    volatile page_table_t *table;

    if (pde == 0) {
        table = paging_create_table(directory_index, user);
    } else {
        if (!(pde & PAGING_PRESENT) || !(pde & PAGING_WRITABLE) ||
            (pde & PAGING_PDE_PS) || (pde & PAGING_USER) != (flags & PAGING_USER)) {
            return false;
        }
        table = paging_get_table(directory_index);
    }

    if (table == NULL || table->entries[table_index] != 0) {
        return false;
    }

    table->entries[table_index] = phys | PAGING_PRESENT | flags;
    paging_flush_tlb();
    return true;
}

bool vmm_unmap_page(uint32_t virt)
{
    const uint32_t identity_end = PAGING_TABLE_ENTRIES * PAGING_PAGE_SIZE;
    if (virt < identity_end || virt >= PAGING_RECURSIVE_TABLES_BASE ||
        paging_page_offset(virt)) {
        return false;
    }

    uint32_t directory_index = paging_directory_index(virt);
    uint32_t table_index = paging_table_index(virt);
    volatile page_directory_t *directory = paging_get_directory();
    pde_t pde = directory->entries[directory_index];
    if (!(pde & PAGING_PRESENT) || !(pde & PAGING_WRITABLE) ||
        (pde & PAGING_PDE_PS) || ((pde & PAGING_USER) && virt >= PAGING_USER_END)) {
        return false;
    }

    volatile page_table_t *table = paging_get_table(directory_index);
    if (table == NULL || !(table->entries[table_index] & PAGING_PRESENT) ||
        (table->entries[table_index] & PAGING_USER) != (pde & PAGING_USER)) {
        return false;
    }

    table->entries[table_index] = 0;
    paging_flush_tlb();
    return true;
}
