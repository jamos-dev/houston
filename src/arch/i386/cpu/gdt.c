/* Houston - Global Descriptor Table implementation */

#include "arch/i386/gdt.h"
#include "arch/i386/tss.h"
#include "kernel/console/printk.h"

extern char _boot_stack_pointer;

static struct gdt_entry gdt[GDT_ENTRIES];
static struct gdt_ptr gdt_ptr;
static struct tss_entry tss = {
    /* GDT selectors at RPL 0 are byte offsets into the table. */
    .ss0 = GDT_DATA * sizeof(struct gdt_entry),
    /* No I/O bitmap. Its offset is beyond the descriptor limit. */
    .iomap_base = sizeof(struct tss_entry)
};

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

    /* Flat 32-bit DPL 3 segments: readable code and writable data. */
    gdt_set_entry(GDT_USER_CODE, 0, 0xFFFFFFFF, 0xFA, 0xCF);
    gdt_set_entry(GDT_USER_DATA, 0, 0xFFFFFFFF, 0xF2, 0xCF);

    tss.esp0 = (uint32_t)(uintptr_t)&_boot_stack_pointer;

    /* Present, DPL 0, available 32-bit TSS with a byte-granular limit. */
    gdt_set_entry(GDT_TSS, (uint32_t)(uintptr_t)&tss, sizeof(tss) - 1,
                  0x89, 0x00);

    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base  = (uint32_t)&gdt;

    gdt_load(&gdt_ptr);
    tss_load(GDT_TSS * sizeof(struct gdt_entry));
    printk("GDT initialized OK\n");
}

#ifdef RING3_TESTS
const struct tss_entry *gdt_test_tss(void)
{
    return &tss;
}
#endif
