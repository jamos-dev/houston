/* Houston - Initial i386 paging structures */

#include "arch/i386/paging.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

extern char _boot_stack_pointer;

static uint32_t page_directory_phys = PMM_INVALID_FRAME;
static uint32_t first_page_table_phys = PMM_INVALID_FRAME;

bool paging_user_readable(uint32_t address, uint32_t length)
{
    if (!length || address < PAGING_USER_START || address >= PAGING_USER_END ||
        length > PAGING_USER_END - address) {
        return false;
    }

    const uint32_t end = address + length;
    const uint32_t required = PAGING_PRESENT | PAGING_USER;
    for (uint32_t page = paging_entry_address(address); page < end; page += PAGING_PAGE_SIZE) {
        uint32_t index = paging_directory_index(page);
        if (!(paging_get_directory()->entries[index] & PAGING_USER)) {
            return false;
        }
        /* paging_get_table rejects absent PDEs and large pages. */
        volatile page_table_t *table = paging_get_table(index);
        if (!table || (table->entries[paging_table_index(page)] & required) != required) {
            return false;
        }
    }
    return true;
}

volatile page_table_t *paging_create_table(uint32_t directory_index, bool user)
{
    if (directory_index == 0 || directory_index >= PAGING_RECURSIVE_INDEX ||
        (user && directory_index >= paging_directory_index(PAGING_USER_END))) {
        return NULL;
    }

    volatile page_directory_t *directory = paging_get_directory();
    if (directory->entries[directory_index] != 0) {
        return NULL;
    }

    uint32_t phys = pmm_alloc_frame();
    if (phys == PMM_INVALID_FRAME) {
        return NULL;
    }
    if (phys % PAGING_PAGE_SIZE != 0) {
        printk("FATAL: PMM returned unaligned frame 0x%08x\n", phys);
        cpu_halt();
        return NULL;
    }

    /* Keep the target range unused until the recursive alias is cleared. */
    directory->entries[directory_index] = phys | PAGING_PRESENT | PAGING_WRITABLE;
    paging_flush_tlb();

    volatile page_table_t *table = paging_get_table(directory_index);
    if (table == NULL) {
        directory->entries[directory_index] = 0;
        paging_flush_tlb();
        pmm_free_frame(phys);
        return NULL;
    }

    for (uint32_t i = 0; i < PAGING_TABLE_ENTRIES; ++i) {
        table->entries[i] = 0;
    }
    /* Expose the range only after clearing every stale PTE. */
    if (user) {
        directory->entries[directory_index] |= PAGING_USER;
    }
    paging_flush_tlb();
    return table;
}

static void paging_identity_map_first_4mb(page_table_t *table)
{
    for (uint32_t i = 0; i < PAGING_TABLE_ENTRIES; i++) {
        uint32_t address = i * PAGING_PAGE_SIZE;
        table->entries[i] = address | PAGING_PRESENT | PAGING_WRITABLE;
    }
}

static bool paging_verify_recursive_mapping(void)
{
    volatile page_directory_t *directory = paging_get_directory();
    const uint32_t flags = PAGING_PRESENT | PAGING_WRITABLE;
    const uint32_t mask = ~(PAGING_ACCESSED | PAGING_DIRTY);

    if ((directory->entries[0] & mask) != (first_page_table_phys | flags) ||
        (directory->entries[PAGING_RECURSIVE_INDEX] & mask) != (page_directory_phys | flags)) {
        return false;
    }

    for (uint32_t i = 1; i < PAGING_RECURSIVE_INDEX; i++) {
        if (directory->entries[i] & PAGING_PRESENT) {
            return false;
        }
    }

    volatile page_table_t *table = paging_get_table(0);
    if (!table) {
        return false;
    }
    for (uint32_t i = 0; i < PAGING_TABLE_ENTRIES; i++) {
        if ((table->entries[i] & mask) != (i * PAGING_PAGE_SIZE | flags)) {
            return false;
        }
    }

    printk("[PAGING] Recursive PDE: 0x%08x\n", directory->entries[PAGING_RECURSIVE_INDEX]);
    printk("[PAGING] Recursive directory: 0x%08x\n", (uint32_t)(uintptr_t)directory);
    printk("[PAGING] Recursive tables:    0x%08x\n", (uint32_t)(uintptr_t)table);
    return true;
}

bool paging_release_empty_table(uint32_t directory_index)
{
    if (directory_index == 0 || directory_index >= PAGING_RECURSIVE_INDEX) {
        return false;
    }

    volatile page_directory_t *directory = paging_get_directory();
    pde_t pde = directory->entries[directory_index];
    if (!(pde & PAGING_PRESENT) || !(pde & PAGING_WRITABLE) ||
        (pde & PAGING_PDE_PS) ||
        ((pde & PAGING_USER) && directory_index >= paging_directory_index(PAGING_USER_END))) {
        return false;
    }

    volatile page_table_t *table = paging_get_table(directory_index);
    if (table == NULL) {
        return false;
    }

    for (uint32_t i = 0; i < PAGING_TABLE_ENTRIES; ++i) {
        if (table->entries[i] != 0) {
            return false;
        }
    }

    uint32_t phys = paging_entry_address(pde);
    directory->entries[directory_index] = 0;
    paging_flush_tlb();

    if (!pmm_free_frame(phys)) {
        directory->entries[directory_index] = pde;
        paging_flush_tlb();
        return false;
    }

    return true;
}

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

    /* Direct physical access is valid only until paging is enabled. */
    page_directory_t *directory = (page_directory_t *)(uintptr_t)directory_phys;
    memset(directory, 0, sizeof(*directory));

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

    page_table_t *table = (page_table_t *)(uintptr_t)table_phys;
    memset(table, 0, sizeof(*table));
    directory->entries[0] = table_phys | PAGING_PRESENT | PAGING_WRITABLE;
    paging_identity_map_first_4mb(table);

    page_directory_phys = directory_phys;
    first_page_table_phys = table_phys;
    directory->entries[PAGING_RECURSIVE_INDEX] =
        page_directory_phys | PAGING_PRESENT | PAGING_WRITABLE;

    printk("[PAGING] Page directory: 0x%08x\n", page_directory_phys);
    printk("[PAGING] First page table: 0x%08x\n", first_page_table_phys);
    printk("[PAGING] PDE[0]: 0x%08x\n", directory->entries[0]);
    printk("[PAGING] Structures initialized\n");
    printk("[PAGING] Identity mapping: 0x%08x - 0x%08x\n",
           paging_entry_address(table->entries[0]),
           paging_entry_address(table->entries[PAGING_TABLE_ENTRIES - 1]) | PAGING_OFFSET_MASK);
    printk("[PAGING] Mapped pages: %u\n", PAGING_TABLE_ENTRIES);
    printk("[PAGING] PTE[0]: 0x%08x\n", table->entries[0]);
    printk("[PAGING] PTE[184]: 0x%08x\n", table->entries[184]); /* VGA text buffer */
    printk("[PAGING] PTE[256]: 0x%08x\n", table->entries[256]); /* 1 MiB */
    printk("[PAGING] PTE[1023]: 0x%08x\n", table->entries[PAGING_TABLE_ENTRIES - 1]);
    const uint32_t limit = PAGING_TABLE_ENTRIES * PAGING_PAGE_SIZE;
    if ((uintptr_t)&_boot_stack_pointer > limit ||
        directory_phys >= limit || table_phys >= limit ||
        directory->entries[0] != (table_phys | PAGING_PRESENT | PAGING_WRITABLE) ||
        directory->entries[PAGING_RECURSIVE_INDEX] !=
            (directory_phys | PAGING_PRESENT | PAGING_WRITABLE)) {
        printk("FATAL: Invalid initial paging layout\n");
        cpu_halt();
        return;
    }

    for (uint32_t i = 0; i < PAGING_TABLE_ENTRIES; i++) {
        if (table->entries[i] != (i * PAGING_PAGE_SIZE | PAGING_PRESENT | PAGING_WRITABLE)) {
            printk("FATAL: Invalid identity mapping at PTE[%u]\n", i);
            cpu_halt();
            return;
        }
    }

    printk("[PAGING] Enabling paging...\n");
    paging_enable(page_directory_phys);
    printk("[PAGING] Paging enabled successfully\n");
    if (!paging_verify_recursive_mapping()) {
        printk("FATAL: Invalid recursive mapping\n");
        cpu_halt();
        return;
    }
    printk("[PAGING] Recursive mapping verified\n");
}
