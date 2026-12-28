/* Houston - Initial user stack */

#include "kernel/memory/user_stack.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/vmm.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

_Static_assert(USER_STACK_TOP % PAGING_PAGE_SIZE == 0, "Unaligned user stack");
_Static_assert((USER_STACK_GUARD >> PAGING_DIRECTORY_SHIFT) ==
               ((USER_STACK_TOP - 1) >> PAGING_DIRECTORY_SHIFT),
               "User stack and guard must share one page table");

bool user_stack_init(void)
{
    uint32_t index = paging_directory_index(USER_STACK_BOTTOM);
    volatile page_directory_t *directory = paging_get_directory();
    /* An empty slot guarantees an absent guard and exclusive table ownership. */
    if (directory->entries[index] != 0) {
        return false;
    }

    uint32_t frames[USER_STACK_PAGES];
    uint32_t mapped = 0;
    while (mapped < USER_STACK_PAGES) {
        uint32_t address = USER_STACK_BOTTOM + mapped * PAGING_PAGE_SIZE;
        frames[mapped] = pmm_alloc_frame();
        if (frames[mapped] == PMM_INVALID_FRAME) {
            goto rollback;
        }
        if (!vmm_map_page(address, frames[mapped], PAGING_USER | PAGING_WRITABLE)) {
            if (!pmm_free_frame(frames[mapped])) {
                goto fatal;
            }
            goto rollback;
        }
        ++mapped;
    }

    /* No user code can run during boot. Clear through the virtual mapping. */
    memset((void *)(uintptr_t)USER_STACK_BOTTOM, 0, USER_STACK_SIZE);
    return true;

rollback:
    while (mapped > 0) {
        --mapped;
        uint32_t address = USER_STACK_BOTTOM + mapped * PAGING_PAGE_SIZE;
        if (!vmm_unmap_page(address) || !pmm_free_frame(frames[mapped])) {
            goto fatal;
        }
    }
    if (directory->entries[index] != 0 && !paging_release_empty_table(index)) {
        goto fatal;
    }
    return false;

fatal:
    printk("FATAL: User stack rollback failed\n");
    cpu_halt();
    return false;
}
