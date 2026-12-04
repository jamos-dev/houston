/* Houston - Kernel main entry point */

#include "vga.h"
#include "gdt.h"
#include "printk.h"
#include "multiboot.h"

void kernel_main(unsigned int magic, struct multiboot_info *mbi) {
    /* Verify multiboot magic */
    if (magic != MULTIBOOT_MAGIC) {
        while (1) {
            __asm__ volatile("hlt");
        }
    }

    /* Clear screen and print welcome message */
    vga_clear();
    printk("Houston Kernel v0.1\n");
    printk("Multiboot loaded OK\n");

    /* Initialize GDT */
    gdt_init();

    /* Halt loop */
    while (1) {
        __asm__ volatile("hlt");
    }
}
