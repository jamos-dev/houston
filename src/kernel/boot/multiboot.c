/* Houston - Multiboot 1 information parser and memory map printer */

#include "kernel/boot/multiboot.h"
#include "kernel/console/printk.h"
#include "drivers/video/vga.h"

#include <stdint.h>

/* Maximum length for command line and bootloader name output */
#define MAX_STRING_LEN 256

/* Print a single hex character directly to VGA (bypasses printk recursion) */
static void putchar_hex(char c) {
    vga_putchar(c);
}

/* Print a 64-bit value in hexadecimal (high 32 bits then low 32 bits) */
static void print_hex64(uint64_t value) {
    const char hex[] = "0123456789abcdef";
    uint32_t high = (uint32_t)(value >> 32);
    uint32_t low = (uint32_t)(value & 0xFFFFFFFF);
    int i;

    /* Print high 32 bits (8 hex digits) */
    for (i = 7; i >= 0; i--) {
        uint32_t nibble = (high >> (i * 4)) & 0xF;
        if (nibble != 0 || i == 0) {
            putchar_hex(hex[nibble]);
        }
    }
    /* Always print low 32 bits (8 hex digits) */
    for (i = 7; i >= 0; i--) {
        uint32_t nibble = (low >> (i * 4)) & 0xF;
        putchar_hex(hex[nibble]);
    }
}

/* Print a safe substring (max MAX_STRING_LEN bytes) from a physical address */
static void print_safe_string(uint32_t addr) {
    const char *ptr = (const char *)(uintptr_t)addr;
    uint32_t i;

    for (i = 0; i < MAX_STRING_LEN; i++) {
        char c = ptr[i];
        if (c == '\0') {
            break;
        }
        putchar_hex(c);
    }
}

/* Convert memory type to string */
static const char *mmap_type_str(uint32_t type) {
    switch (type) {
        case MULTIBOOT_MEMORY_AVAILABLE: return "Available";
        case MULTIBOOT_MEMORY_RESERVED:  return "Reserved";
        case MULTIBOOT_MEMORY_ACPI:      return "ACPI Reclaimable";
        case MULTIBOOT_MEMORY_NVS:       return "ACPI NVS";
        case MULTIBOOT_MEMORY_BADRAM:    return "Bad RAM";
        default:                         return "Unknown";
    }
}

/* Validate Multiboot info. Returns 0 on success, -1 on failure. */
int multiboot_init(uint32_t magic, uint32_t mbi_addr) {
    struct multiboot_info *mbi;

    /* Check magic number */
    if (magic != MULTIBOOT_MAGIC) {
        printk("[BOOT] ERROR: Invalid Multiboot magic 0x%08x\n", magic);
        return -1;
    }

    /* Check MBI address is non-zero */
    if (mbi_addr == 0) {
        printk("[BOOT] ERROR: Null MBI pointer\n");
        return -1;
    }

    mbi = (struct multiboot_info *)(uintptr_t)mbi_addr;

    printk("[BOOT] Multiboot Magic: 0x2BADB002\n");
    printk("[BOOT] MBI address: 0x%08x\n", mbi_addr);

    /* Flags field must be at offset 0 */
    printk("[BOOT] MBI flags: 0x%08x\n", mbi->flags);

    return 0;
}

/* Print Multiboot general information */
void multiboot_print_info(const struct multiboot_info *mbi) {
    /* Bootloader name */
    if (mbi->flags & MULTIBOOT_INFO_BOOT_LOADER) {
        printk("[BOOT] Bootloader: ");
        print_safe_string(mbi->boot_loader_name);
        printk("\n");
    } else {
        printk("[BOOT] Bootloader: Unknown\n");
    }

    /* Command line */
    if (mbi->flags & MULTIBOOT_INFO_CMDLINE) {
        printk("[BOOT] Command line: ");
        print_safe_string(mbi->cmdline);
        printk("\n");
    } else {
        printk("[BOOT] Command line: Not provided\n");
    }

    /* Memory info (lower/upper) — for reference only, not a replacement for mmap */
    if (mbi->flags & MULTIBOOT_INFO_MEMORY) {
        printk("[BOOT] Memory: %u KB lower, %u KB upper\n",
               mbi->mem_lower, mbi->mem_upper);
    }

    /* Boot device */
    if (mbi->flags & MULTIBOOT_INFO_BOOTDEV) {
        printk("[BOOT] Boot device: 0x%08x\n", mbi->boot_device);
    }
}

/* Print Memory Map entries with full safety checks */
void multiboot_print_mmap(const struct multiboot_info *mbi) {
    const struct multiboot_mmap_entry *entry;
    const uint8_t *mmap_start;
    const uint8_t *mmap_end;
    uint32_t count = 0;
    uint64_t total_available = 0;
    uint64_t total_reserved = 0;

    if (!mbi) {
        printk("[MMAP] ERROR: Null MBI\n");
        return;
    }

    /* Check if memory map is requested and available */
    if (!(mbi->flags & MULTIBOOT_INFO_MEM_MAP)) {
        printk("[MMAP] Not available (flag not set)\n");
        return;
    }

    /* Validate mmap_addr and mmap_length */
    if (mbi->mmap_addr == 0) {
        printk("[MMAP] ERROR: mmap_addr is null\n");
        return;
    }

    if (mbi->mmap_length == 0) {
        printk("[MMAP] ERROR: mmap_length is zero\n");
        return;
    }

    mmap_start = (const uint8_t *)(uintptr_t)mbi->mmap_addr;
    mmap_end = mmap_start + mbi->mmap_length;

    printk("[MMAP] Physical Memory Map (%u bytes):\n", mbi->mmap_length);
    printk("[MMAP] ---------------------------------\n");

    entry = (const struct multiboot_mmap_entry *)mmap_start;

    while ((const uint8_t *)entry + sizeof(uint32_t) < mmap_end) {
        uint32_t entry_size = entry->size;

        /* Check size is non-zero */
        if (entry_size == 0) {
            printk("[MMAP] ERROR: Zero size entry at 0x%08x, stopping\n",
                   (uint32_t)(uintptr_t)(const void *)entry);
            break;
        }

        /* Minimum valid size is 20 bytes (size + addr + len + type) */
        if (entry_size < 20) {
            printk("[MMAP] ERROR: Entry too small (size=%u), stopping\n", entry_size);
            break;
        }

        /* Check that the full entry fits within the remaining region */
        if ((const uint8_t *)entry + sizeof(uint32_t) + entry_size > mmap_end) {
            printk("[MMAP] ERROR: Entry extends beyond mmap boundary, stopping\n");
            break;
        }

        /* Check for overflow in address calculation */
        if ((const uint8_t *)entry + sizeof(uint32_t) + entry_size < (const uint8_t *)entry) {
            printk("[MMAP] ERROR: Overflow detected, stopping\n");
            break;
        }

        printk("[MMAP] Base: 0x");
        print_hex64(entry->addr);
        printk(" Length: 0x");
        print_hex64(entry->len);
        printk(" Type: %s (%u)\n", mmap_type_str(entry->type), entry->type);

        /* Accumulate totals by type */
        if (entry->type == MULTIBOOT_MEMORY_AVAILABLE) {
            total_available += entry->len;
        } else {
            total_reserved += entry->len;
        }

        count++;

        /* Move to next entry: skip 'size' field (4 bytes) + entry->size */
        entry = (const struct multiboot_mmap_entry *)
            ((const uint8_t *)entry + sizeof(uint32_t) + entry_size);
    }

    printk("[MMAP] ---------------------------------\n");
    printk("[MMAP] Total entries: %u\n", count);
    printk("[MMAP] Available: 0x");
    print_hex64(total_available);
    printk(" (%u KB)\n", (uint32_t)(total_available / 1024));
    printk("[MMAP] Reserved:  0x");
    print_hex64(total_reserved);
    printk(" (%u KB)\n", (uint32_t)(total_reserved / 1024));
}

/* Print boot modules */
void multiboot_print_modules(const struct multiboot_info *mbi) {
    const struct multiboot_module *mod;
    uint32_t i;

    if (!mbi) {
        printk("[MODS] ERROR: Null MBI\n");
        return;
    }

    if (!(mbi->flags & MULTIBOOT_INFO_MODS)) {
        printk("[MODS] Not available\n");
        return;
    }

    if (mbi->mods_count == 0) {
        printk("[MODS] No modules loaded\n");
        return;
    }

    printk("[MODS] Modules: %u\n", mbi->mods_count);

    mod = (const struct multiboot_module *)(uintptr_t)mbi->mods_addr;

    for (i = 0; i < mbi->mods_count; i++) {
        uint32_t start = mod[i].mod_start;
        uint32_t end = mod[i].mod_end;
        uint32_t size;

        /* Validate mod_end >= mod_start */
        if (end < start) {
            printk("[MODS] [%u] ERROR: mod_end < mod_start, skipping\n", i);
            continue;
        }

        size = end - start;

        printk("[MODS] [%u] 0x%08x - 0x%08x (%u KB)",
               i, start, end, size / 1024);

        if (mbi->flags & MULTIBOOT_INFO_CMDLINE && mod[i].string != 0) {
            printk(" cmd: ");
            print_safe_string(mod[i].string);
        }
        printk("\n");
    }
}
