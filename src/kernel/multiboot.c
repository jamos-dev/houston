/* Houston - Multiboot information parser and memory map printer */

#include "multiboot.h"
#include "printk.h"

/* Print a 32-bit value in hexadecimal */
static void print_hex(unsigned int value) {
    const char hex[] = "0123456789abcdef";
    unsigned int shift = 28;
    int started = 0;

    for (int i = 0; i < 8; i++) {
        unsigned int nibble = (value >> shift) & 0xF;
        if (nibble != 0 || started || i == 7) {
            printk("%c", hex[nibble]);
            started = 1;
        }
        shift -= 4;
    }
}

/* Convert memory type to string */
static const char *mmap_type_str(unsigned int type) {
    switch (type) {
        case MMAP_TYPE_USABLE:          return "Usable";
        case MMAP_TYPE_RESERVED:        return "Reserved";
        case MMAP_TYPE_ACPI_RECLAIMABLE:return "ACPI Reclaimable";
        case MMAP_TYPE_ACPI_NVS:        return "ACPI NVS";
        case MMAP_TYPE_BAD_RAM:         return "Bad RAM";
        default:                        return "Unknown";
    }
}

/* Print total memory in megabytes */
static void print_mem_mb(unsigned int kb) {
    unsigned int mb = kb / 1024;
    printk("%u MB", mb);
}

/* Print multiboot information and memory map */
void multiboot_print_info(struct multiboot_info *mbi) {
    if (!mbi) {
        printk("Multiboot: NO INFO\n");
        return;
    }

    /* Check if memory map is available */
    if (!(mbi->flags & MBI_FLAG_MEM)) {
        printk("Multiboot: NO MEMORY MAP\n");
        return;
    }

    printk("Multiboot loaded OK\n");
    printk("  Memory: %u KB lower, %u KB upper\n",
           mbi->mem_lower, mbi->mem_upper);

    /* Parse and print memory map */
    struct mmap_entry *entry = (struct mmap_entry *)mbi->mmap_addr;
    unsigned int remaining = mbi->mmap_length;
    unsigned int usable = 0;
    unsigned int reserved = 0;

    printk("  Memory map (%u bytes):\n", mbi->mmap_length);

    while (remaining >= sizeof(struct mmap_entry)) {
        unsigned int base = entry->base_low | ((unsigned long)entry->base_high << 32);
        unsigned int length = entry->len_low | ((unsigned long)entry->len_high << 32);
        unsigned int type = entry->type;

        if (type == MMAP_TYPE_USABLE) {
            usable += length;
        } else {
            reserved += length;
        }

        printk("    0x%x - 0x%x (%u KB) [%s]\n",
               entry->base_low,
               entry->base_low + entry->len_low,
               entry->len_low / 1024,
               mmap_type_str(type));

        remaining -= entry->size;
        entry = (struct mmap_entry *)((char *)entry + entry->size);
    }

    printk("  Total: %u KB usable, %u KB reserved\n",
           usable / 1024, reserved / 1024);
}
