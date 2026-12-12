/* Houston - Global Descriptor Table implementation */

#include "arch/i386/gdt.h"
#include "kernel/console/printk.h"

static struct gdt_entry gdt[GDT_ENTRIES];
static struct gdt_ptr gdt_ptr;

static void gdt_set_entry(uint32_t num, uint32_t base, uint32_t limit,
                          uint8_t access, uint8_t granularity) {
    gdt[num].base_low    = base & 0xFFFF;
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high   = (base >> 24) & 0xFF;

    gdt[num].limit_low   = limit & 0xFFFF;
    gdt[num].flags_limit = ((limit >> 16) & 0x0F) | (granularity & 0xF0);

    gdt[num].access = access;
}

void gdt_init(void) {
    gdt_set_entry(GDT_NULL, 0, 0, 0, 0);

    gdt_set_entry(GDT_CODE, 0, 0xFFFFFFFF, 0x9A, 0xCF);

    gdt_set_entry(GDT_DATA, 0, 0xFFFFFFFF, 0x92, 0xCF);

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base  = (uint32_t)&gdt;

    gdt_load(&gdt_ptr);
    printk("GDT initialized OK\n");
}
