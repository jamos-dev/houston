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
#ifdef FAT16_TESTS
#include "kernel/tests/fat16_test.h"
#elif defined(FS_TESTS)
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
#include "kernel/fat16.h"
#include "kernel/ramfs.h"
#include "kernel/shell/shell.h"

static void check_fat16_geometry(void)
{
    struct fat16_bpb bpb;
    struct fat16_layout layout;
    enum fat16_result result = fat16_read_bpb(&bpb);
    if (result == FAT16_OK) {
        printk("[FAT16] BPB: %u sectors, %u bytes/sector, %u sectors/cluster\n",
               bpb.total_sectors, (unsigned)bpb.bytes_per_sector,
               (unsigned)bpb.sectors_per_cluster);
        result = fat16_compute_layout(&bpb, &layout);
    }

    switch (result) {
    case FAT16_OK:
        printk("[FAT16] FAT start: %u\n", layout.fat_start);
        printk("[FAT16] Root directory start: %u\n", layout.root_start);
        printk("[FAT16] Root directory sectors: %u\n", layout.root_sectors);
        printk("[FAT16] Data start: %u\n", layout.data_start);
        printk("[FAT16] Clusters: %u\n", layout.cluster_count);
        printk("[FAT16] Volume geometry valid\n");
        break;
    case FAT16_ERR_IO:
        printk("[FAT16] Cannot read boot sector\n");
        break;
    case FAT16_ERR_SIGNATURE:
        printk("[FAT16] Invalid boot signature\n");
        break;
    case FAT16_ERR_BPB:
        printk("[FAT16] Invalid or unsupported BPB\n");
        break;
    case FAT16_ERR_INVALID_ARGUMENT:
        printk("[FAT16] Invalid argument\n");
        break;
    case FAT16_ERR_LAYOUT:
        printk("[FAT16] Invalid volume layout\n");
        break;
    case FAT16_ERR_FAT12_RANGE:
        printk("[FAT16] Cluster count in FAT12 range\n");
        break;
    case FAT16_ERR_FAT32_RANGE:
        printk("[FAT16] Cluster count in FAT32 range\n");
        break;
    case FAT16_ERR_FAT_TOO_SMALL:
        printk("[FAT16] FAT too small for cluster count\n");
        break;
    case FAT16_ERR_FAT_MISMATCH:
    case FAT16_ERR_INVALID_LINK:
    case FAT16_ERR_CHAIN_SHORT:
    case FAT16_ERR_CHAIN_LONG:
    case FAT16_ERR_INVALID_NAME:
    case FAT16_ERR_NOT_FOUND:
    case FAT16_ERR_BUFFER_TOO_SMALL:
    case FAT16_ERR_READ_ONLY:
    case FAT16_ERR_SIZE_MISMATCH:
    case FAT16_ERR_NAME_EXISTS:
    case FAT16_ERR_ROOT_FULL:
    case FAT16_ERR_LFN:
    case FAT16_ERR_NO_SPACE:
        /* Geometry checks never read FAT entries. */
        printk("[FAT16] Unexpected FAT entry error during geometry check\n");
        break;
    }
}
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

#ifdef FAT16_TESTS
    pic_unmask_irq(0);
    cpu_interrupts_enable(); /* ATA polling uses PIT ticks. */
    fat16_run_tests();
#elif defined(FS_TESTS)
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

        check_fat16_geometry();
    }
    shell_run();
#endif

    /* Halt loop */
    cpu_halt();
}
