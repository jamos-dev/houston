/* Houston - Multiboot 1 definitions */

#ifndef MULTIBOOT_H
#define MULTIBOOT_H

/* Multiboot magic number */
#define MULTIBOOT_MAGIC 0x2BADB002

/* Multiboot Information Structure flags */
#define MBI_FLAG_MEM    (1 << 0)
#define MBI_FLAG_BOOT   (1 << 1)
#define MBI_FLAG_CMD    (1 << 2)
#define MBI_FLAG_MOD    (1 << 3)
#define MBI_FLAG_NOTE   (1 << 4)
#define MBI_FLAG_SMAP   (1 << 6)
#define MBI_FLAG_FWKS   (1 << 7)

/* Multiboot Information Structure */
struct multiboot_info {
    unsigned int flags;
    unsigned int mem_lower;
    unsigned int mem_upper;
    unsigned int boot_device;
    unsigned int cmdline;
    unsigned int mods_count;
    unsigned int mods_addr;
    unsigned int symtab_u;
    unsigned int symtab_u2;
    unsigned int mmap_length;
    unsigned int mmap_addr;
};

#endif /* MULTIBOOT_H */
