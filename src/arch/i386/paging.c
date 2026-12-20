/* Houston - Initial i386 paging structures */

#include "arch/i386/paging.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

static uint32_t page_directory_phys = PMM_INVALID_FRAME;
static uint32_t first_page_table_phys = PMM_INVALID_FRAME;

void paging_init(void)
{
    printk("[PAGING] Initializing\n");

    uint32_t directory_phys = pmm_alloc_frame();
    if (directory_phys == PMM_INVALID_FRAME ||
        directory_phys % PAGING_PAGE_SIZE != 0) {
        printk("FATAL: Invalid page directory allocation\n");
        cpu_halt();
        return;
    }

    uint32_t table_phys = pmm_alloc_frame();
    if (table_phys == PMM_INVALID_FRAME ||
        table_phys % PAGING_PAGE_SIZE != 0 || table_phys == directory_phys) {
        if (!pmm_free_frame(directory_phys)) {
            printk("FATAL: Failed to release page directory\n");
        }
        printk("FATAL: Invalid page table allocation\n");
        cpu_halt();
        return;
    }

    /* Flat segments and disabled paging allow direct physical access here. */
    page_directory_t *directory = (page_directory_t *)(uintptr_t)directory_phys;
    page_table_t *table = (page_table_t *)(uintptr_t)table_phys;
    memset(directory, 0, sizeof(*directory));
    memset(table, 0, sizeof(*table));
    directory->entries[0] = table_phys | PAGING_PRESENT | PAGING_WRITABLE;

    page_directory_phys = directory_phys;
    first_page_table_phys = table_phys;

    printk("[PAGING] Page directory: 0x%08x\n", page_directory_phys);
    printk("[PAGING] First page table: 0x%08x\n", first_page_table_phys);
    printk("[PAGING] PDE[0]: 0x%08x\n", directory->entries[0]);
    printk("[PAGING] Structures initialized\n");
    printk("[PAGING] Paging remains disabled\n");
}
