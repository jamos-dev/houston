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

    /* Halt loop */
    cpu_halt();
}
