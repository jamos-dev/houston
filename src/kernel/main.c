/* Houston - Kernel main entry point */

#include "vga.h"
#include "gdt.h"
#include "idt.h"
#include "pit.h"
#include "printk.h"
#include "multiboot.h"
#include "pic.h"
#include "cpu.h"

void kernel_main(unsigned int magic, struct multiboot_info *mbi) {
    /* Verify multiboot magic */
    if (magic != MULTIBOOT_MAGIC) {
        cpu_halt();
    }

    /* Clear screen and print welcome message */
    vga_clear();
    printk("Houston Kernel v0.1\n");
    printk("Multiboot loaded OK\n");

    /* Initialize GDT */
    gdt_init();
    printk("GDT initialized OK\n");

    /* Initialize IDT */
    idt_init();
    printk("IDT initialized OK\n");

    /* Initialize PIC (master + slave) */
    pic_init();

    /* Register PIC handlers in IDT */
    idt_register_pic();

    /* Initialize PIT (Programmable Interval Timer) */
    pit_init();

    /* Halt loop */
    cpu_halt();
}
