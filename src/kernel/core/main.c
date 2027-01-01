/* Houston - Kernel main entry point */

#include <stdint.h>

#include "drivers/video/vga.h"
#include "arch/i386/gdt.h"
#include "arch/i386/idt.h"
#include "arch/i386/pit.h"
#include "kernel/console/printk.h"
#include "kernel/boot/multiboot.h"
#include "arch/i386/pic.h"
#include "arch/i386/cpu.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/user_stack.h"
#include "kernel/thread.h"
#include "arch/i386/paging.h"
#ifdef FS_TESTS
#include "kernel/tests/fs_test.h"
#elif defined(RAMFS_TESTS)
#include "kernel/tests/ramfs_test.h"
#elif defined(RING3_TESTS)
#include "kernel/tests/ring3_test.h"
#elif defined(VMM_TESTS)
#include "kernel/tests/vmm_test.h"
#include "kernel/tests/user_stack_test.h"
#elif defined(THREAD_TESTS)
#include "kernel/tests/thread_test.h"
#elif defined(THREAD_LIST_TESTS)
#include "kernel/tests/thread_list_test.h"
#elif defined(HEAP_TESTS)
#include "kernel/tests/heap_test.h"
#else
#include "drivers/input/keyboard.h"
#include "drivers/ata.h"
#include "kernel/ramfs.h"
#include "kernel/shell/shell.h"
#endif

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

    paging_init();

#ifdef VMM_TESTS
    if (!vmm_run_tests()) {
        cpu_halt();
    }
#endif

    if (!heap_init()) {
        printk("FATAL: Heap initialization failed\n");
        cpu_halt();
    }

#ifdef VMM_TESTS
    if (!user_stack_run_tests()) {
        cpu_halt();
    }
#else
    if (!user_stack_init()) {
        printk("FATAL: User stack initialization failed\n");
        cpu_halt();
    }
#endif

    if (!thread_init()) {
        printk("FATAL: Boot thread initialization failed\n");
        cpu_halt();
    }

#ifdef HEAP_TESTS
    if (!heap_run_tests()) {
        cpu_halt();
    }
#endif

#ifdef FS_TESTS
    fs_run_tests();
#elif defined(RAMFS_TESTS)
    ramfs_run_tests();
#elif defined(RING3_TESTS)
    ring3_run_tests();
#elif defined(THREAD_TESTS)
    thread_run_tests();
#elif defined(THREAD_LIST_TESTS)
    thread_list_run_tests();
#elif !defined(VMM_TESTS) && !defined(HEAP_TESTS)
    if (!ramfs_init()) {
        printk("FATAL: RAMFS initialization failed\n");
        cpu_halt();
    }
    printk("[RAMFS] Root directory ready\n");

    if (!keyboard_init()) {
        printk("FATAL: Keyboard initialization failed\n");
        cpu_halt();
    }
    printk("[PS/2] IRQ1 ready\n");
    shell_init();
    pic_unmask_irq(0);
    cpu_interrupts_enable(); /* ATA polling uses PIT ticks. */
    enum ata_result probe = ata_init();
    if (probe == ATA_ERR_NO_DEVICE) {
        printk("[ATA] No device detected\n");
    } else if (probe == ATA_OK) {
        uint32_t sectors = ata_sector_count();
        printk("[ATA] Primary master detected\n");
        printk("[ATA] LBA28 supported\n");
        printk("[ATA] Sectors: %u\n", sectors);
        printk("[ATA] Capacity: %u MiB\n", sectors / 2048u); /* 512-byte sectors */
    }
    shell_run();
#endif

    /* Halt loop */
    cpu_halt();
}
