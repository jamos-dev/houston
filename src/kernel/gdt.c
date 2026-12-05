/* Houston - Global Descriptor Table implementation */

#include "gdt.h"
#include "printk.h"

/* GDT table */
static struct gdt_entry gdt[GDT_ENTRIES];

/* GDT pointer */
static struct gdt_ptr gdt_ptr;

/* Set a GDT entry */
static void gdt_set_entry(unsigned int num, unsigned int base, unsigned int limit, unsigned char access, unsigned char granularity) {
    gdt[num].base_low    = base & 0xFFFF;
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high   = (base >> 24) & 0xFF;

    gdt[num].limit_low   = limit & 0xFFFF;
    gdt[num].flags_limit = ((limit >> 16) & 0x0F) | (granularity & 0xF0);

    gdt[num].access = access;
}

/* Initialize GDT */
void gdt_init(void) {
    printk("Initializing GDT...\n");

    /* Null descriptor - not used, required by CPU */
    gdt_set_entry(GDT_NULL, 0, 0, 0, 0);

    /* Kernel code segment: base=0, limit=4GB, present, ring 0, executable, readable */
    gdt_set_entry(GDT_CODE,
                  0,                    /* base address */
                  0xFFFFFFFF,           /* limit (4GB) */
                  0x9A,                 /* access: present, ring 0, code, executable, readable */
                  0xCF);                /* gran: 4K, 32-bit */

    /* Kernel data segment: base=0, limit=4GB, present, ring 0, writable */
    gdt_set_entry(GDT_DATA,
                  0,                    /* base address */
                  0xFFFFFFFF,           /* limit (4GB) */
                  0x92,                 /* access: present, ring 0, data, writable */
                  0xCF);                /* gran: 4K, 32-bit */

    /* Set GDT pointer and load */
    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base  = (unsigned int)&gdt;

    gdt_load(&gdt_ptr);
}
