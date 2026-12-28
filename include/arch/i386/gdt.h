/* Houston - Global Descriptor Table */

#ifndef GDT_H
#define GDT_H

#include <stdint.h>

/* GDT entry descriptor - 8 bytes */
struct gdt_entry {
    uint16_t limit_low;     /* Limit 15..0 */
    uint16_t base_low;      /* Base 15..0 */
    uint8_t  base_middle;   /* Base 23..16 */
    uint8_t  access;        /* Access byte */
    uint8_t  flags_limit;   /* Flags high + limit 19..16 */
    uint8_t  base_high;     /* Base 31..24 */
} __attribute__((packed));

/* GDT pointer for lgdt instruction - 6 bytes */
struct gdt_ptr {
    uint16_t limit;         /* Size of GDT - 1 */
    uint32_t base;          /* Base address of GDT */
} __attribute__((packed));

#define GDT_ENTRIES 6

/* GDT entry indices */
#define GDT_NULL       0
#define GDT_CODE       1
#define GDT_DATA       2
#define GDT_USER_CODE  3
#define GDT_USER_DATA  4
#define GDT_TSS        5

/* Bits 15:3 select the entry, TI = 0 selects the GDT, RPL = 3. */
#define GDT_USER_CODE_SELECTOR ((GDT_USER_CODE << 3) | 3)
#define GDT_USER_DATA_SELECTOR ((GDT_USER_DATA << 3) | 3)

#ifdef RING3_TESTS
/* Read-only view of the TSS loaded by gdt_init(). */
const struct tss_entry *gdt_test_tss(void);
#endif

void gdt_init(void);
void gdt_load(struct gdt_ptr *ptr);

#endif /* GDT_H */
