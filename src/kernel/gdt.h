/* Houston - Global Descriptor Table */

#ifndef GDT_H
#define GDT_H

/* GDT entry descriptor - 8 bytes */
struct gdt_entry {
    unsigned short limit_low;     /* Limit 15..0 */
    unsigned short base_low;      /* Base 15..0 */
    unsigned char  base_middle;   /* Base 23..16 */
    unsigned char  access;        /* Access byte */
    unsigned char  flags_limit;   /* Flags high + limit 19..16 */
    unsigned char  base_high;     /* Base 31..24 */
} __attribute__((packed));

/* GDT pointer for lgdt instruction - 6 bytes */
struct gdt_ptr {
    unsigned short limit;         /* Size of GDT - 1 */
    unsigned int base;            /* Base address of GDT */
} __attribute__((packed));

/* GDT size - 3 entries */
#define GDT_ENTRIES 3

/* GDT entry indices */
#define GDT_NULL     0
#define GDT_CODE     1
#define GDT_DATA     2

/* Selector values (index * 4 + RPL) */
#define GDT_SELECTOR_NULL (0 << 3)
#define GDT_SELECTOR_CODE (1 << 3)
#define GDT_SELECTOR_DATA (2 << 3)

/* Access byte values */
#define GDT_ACCESS_PRESENT      (1 << 7)
#define GDT_ACCESS_RING_0       (0 << 5)
#define GDT_ACCESS_CODE_SEGMENT (1 << 4)  /* S bit = 1 for code, 0 for data */
#define GDT_ACCESS_EXECUTABLE   (1 << 3)  /* E bit = 1 for executable */
#define GDT_ACCESS_WRITABLE     (1 << 1)  /* RW bit = 1 for writable */
#define GDT_ACCESS_CONSISTENT   (0 << 2)  /* DC bit = 0 for upward consistent */

/* Limit flags */
#define GDT_FLAG_4K_GRANULARITY (1 << 7)
#define GDT_FLAG_32_BIT         (1 << 6)

/* Initialize GDT */
void gdt_init(void);

/* ASM function to load GDT */
void gdt_load(struct gdt_ptr *ptr);

#endif /* GDT_H */
