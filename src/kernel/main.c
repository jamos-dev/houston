/* Houston - Kernel main entry point */

#include <stdint.h>

#include "vga.h"
#include "gdt.h"
#include "idt.h"
#include "pit.h"
#include "printk.h"
#include "multiboot.h"
#include "pic.h"
#include "cpu.h"
#include "memory/pmm.h"

void kernel_main(uint32_t magic, struct multiboot_info *mbi) {
    /* Clear screen and print welcome message */
    vga_clear();
    printk("Houston Kernel v0.1\n");

    /* Initialize GDT */
    gdt_init();

    /* Initialize IDT */
    idt_init();

    /* Initialize PIC (master + slave) */
    pic_init();

    /* Register PIC handlers in IDT */
    idt_register_pic();

    /* Initialize PIT (Programmable Interval Timer) */
    pit_init();

    /* Initialize and print Multiboot information */
    if (multiboot_init(magic, (uint32_t)(uintptr_t)mbi) != 0) {
        printk("FATAL: Multiboot initialization failed\n");
        cpu_halt();
    }

    multiboot_print_info((const struct multiboot_info *)(uintptr_t)mbi);
    multiboot_print_mmap((const struct multiboot_info *)(uintptr_t)mbi);
    multiboot_print_modules((const struct multiboot_info *)(uintptr_t)mbi);

    /* Initialize Physical Memory Manager */
    if (!pmm_init(magic, (uint32_t)(uintptr_t)mbi)) {
        printk("FATAL: PMM initialization failed\n");
        cpu_halt();
    }

    /* PMM basic tests */
    printk("\n[PMM] Running basic tests...\n");

    /* Test A: allocate a frame */
    uint32_t frame1 = pmm_alloc_frame();
    if (frame1 == PMM_INVALID_FRAME) {
        printk("[PMM] TEST FAIL: alloc returned INVALID_FRAME\n");
    } else {
        printk("[PMM] TEST OK: allocated frame at 0x%08x\n", frame1);

        /* Test B: allocate another frame */
        uint32_t frame2 = pmm_alloc_frame();
        if (frame2 == PMM_INVALID_FRAME) {
            printk("[PMM] TEST FAIL: second alloc returned INVALID_FRAME\n");
        } else {
            printk("[PMM] TEST OK: allocated second frame at 0x%08x\n", frame2);

            /* Verify frames are different */
            if (frame1 == frame2) {
                printk("[PMM] TEST FAIL: frames are identical!\n");
            } else {
                printk("[PMM] TEST OK: frames are different\n");
            }

            /* Test C: free first frame */
            if (pmm_free_frame(frame1)) {
                printk("[PMM] TEST OK: freed frame 0x%08x\n", frame1);
            } else {
                printk("[PMM] TEST FAIL: free returned false\n");
            }

            /* Test D: double free should fail */
            if (!pmm_free_frame(frame1)) {
                printk("[PMM] TEST OK: double free correctly rejected\n");
            } else {
                printk("[PMM] TEST FAIL: double free was not rejected!\n");
            }

            /* Test E: verify statistics */
            printk("[PMM] Statistics: total=%u used=%u free=%u\n",
                   pmm_get_total_frames(),
                   pmm_get_used_frames(),
                   pmm_get_free_frames());

            uint32_t total = pmm_get_total_frames();
            uint32_t used = pmm_get_used_frames();
            uint32_t free = pmm_get_free_frames();
            if (total == used + free) {
                printk("[PMM] TEST OK: total == used + free\n");
            } else {
                printk("[PMM] TEST FAIL: total (%u) != used (%u) + free (%u)\n",
                       total, used, free);
            }

            /* Free second frame to restore state */
            pmm_free_frame(frame2);
        }
    }

    printk("\n");

    /* Halt loop */
    cpu_halt();
}
