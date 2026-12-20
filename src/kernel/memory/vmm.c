/* Houston - Virtual address translation */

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
