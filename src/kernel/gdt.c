/* Houston - Global Descriptor Table implementation */

#include "gdt.h"
#include "vga.h"

/* GDT table */
static struct gdt_entry gdt[GDT_ENTRIES];

/* GDT pointer */
static struct gdt_ptr gdt_ptr;

/* Helper to print hex digits */
static char hex_digit(unsigned int n) {
    if (n <= 9) return '0' + n;
    return 'a' + (n - 10);
}

/* Print hex string */
static void print_hex(unsigned int value, unsigned int digits) {
    char buf[9];
    int i;
    for (i = digits - 1; i >= 0; i--) {
        buf[digits - 1 - i] = hex_digit((value >> (i * 4)) & 0xF);
    }
    buf[digits] = '\0';
    vga_putstring(buf);
}

/* Set a GDT entry */
static void gdt_set_entry(unsigned int num, unsigned int base, unsigned int limit, unsigned char access, unsigned char flags) {
    gdt[num].base_low    = base & 0xFFFF;
    gdt[num].base_middle = (base >> 16) & 0xFF;
    gdt[num].base_high   = (base >> 24) & 0xFF;

    gdt[num].limit_low   = limit & 0xFFFF;
    gdt[num].flags_limit = ((limit >> 16) & 0xF) | ((flags & 0xF0) << 4);

    gdt[num].access = access;
}

/* Initialize GDT */
void gdt_init(void) {
    vga_putstring("Initializing GDT...\n");

    /* Null descriptor - not used, required by CPU */
    gdt_set_entry(GDT_NULL, 0, 0, 0, 0);

    /* Kernel code segment: base=0, limit=4GB, present, ring 0, executable, readable */
    gdt_set_entry(GDT_CODE,
                  0,                    /* base address */
                  0xFFFFF,              /* limit (4GB in 4K pages) */
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING_0 | GDT_ACCESS_CODE_SEGMENT | GDT_ACCESS_EXECUTABLE,
                  GDT_FLAG_4K_GRANULARITY | GDT_FLAG_32_BIT);

    /* Kernel data segment: base=0, limit=4GB, present, ring 0, writable */
    gdt_set_entry(GDT_DATA,
                  0,                    /* base address */
                  0xFFFFF,              /* limit (4GB in 4K pages) */
                  GDT_ACCESS_PRESENT | GDT_ACCESS_RING_0 | GDT_ACCESS_DATA_SEGMENT | GDT_ACCESS_READABLE,
                  GDT_FLAG_4K_GRANULARITY | GDT_FLAG_32_BIT);

    /* Set GDT pointer and load */
    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base  = (unsigned int)&gdt;

    gdt_load(&gdt_ptr);

    vga_putstring("GDT initialized OK\n");
    vga_putstring("Code selector: 0x");
    print_hex(GDT_SELECTOR_CODE, 4);
    vga_putstring("\n");
    vga_putstring("Data selector: 0x");
    print_hex(GDT_SELECTOR_DATA, 4);
    vga_putstring("\n");
}
