/* Houston - Multiboot 1 definitions */

#ifndef MULTIBOOT_H
#define MULTIBOOT_H

#include <stdint.h>

/* Multiboot magic number passed in EAX by bootloader */
#define MULTIBOOT_MAGIC 0x2BADB002

/* Multiboot Information Structure flags (bit positions) */
#define MULTIBOOT_INFO_MEMORY       (1u << 0)
#define MULTIBOOT_INFO_BOOTDEV      (1u << 1)
#define MULTIBOOT_INFO_CMDLINE      (1u << 2)
#define MULTIBOOT_INFO_MODS         (1u << 3)
#define MULTIBOOT_INFO_AOUT_SYMS    (1u << 4)
#define MULTIBOOT_INFO_ELF_SHDR     (1u << 5)
#define MULTIBOOT_INFO_MEM_MAP      (1u << 6)
#define MULTIBOOT_INFO_DRIVE_INFO   (1u << 7)
#define MULTIBOOT_INFO_CONFIG_TABLE (1u << 8)
#define MULTIBOOT_INFO_BOOT_LOADER  (1u << 9)
#define MULTIBOOT_INFO_APM_TABLE    (1u << 10)
#define MULTIBOOT_INFO_VBE_INFO     (1u << 11)

/* Memory type constants from Memory Map entries */
#define MULTIBOOT_MEMORY_AVAILABLE  1
#define MULTIBOOT_MEMORY_RESERVED   2
#define MULTIBOOT_MEMORY_ACPI       3
#define MULTIBOOT_MEMORY_NVS        4
#define MULTIBOOT_MEMORY_BADRAM     5

/* Multiboot Information Structure — 88 bytes, packed */
struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
    uint32_t drives_length;
    uint32_t drives_addr;
    uint32_t config_table;
    uint32_t boot_loader_name;
    uint32_t apm_table;
    uint32_t vbe_control_info;
    uint32_t vbe_mode_info;
    uint16_t vbe_mode;
    uint16_t vbe_interface_seg;
    uint16_t vbe_interface_off;
    uint16_t vbe_interface_len;
} __attribute__((packed));

/* Compile-time size check */
_Static_assert(sizeof(struct multiboot_info) == 88,
               "Invalid Multiboot Info size");

/* Memory Map entry — 24 bytes, packed */
struct multiboot_mmap_entry {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} __attribute__((packed));

/* Compile-time size check */
_Static_assert(sizeof(struct multiboot_mmap_entry) == 24,
               "Invalid Multiboot MMap entry size");

/* Boot module descriptor — 16 bytes */
struct multiboot_module {
    uint32_t mod_start;
    uint32_t mod_end;
    uint32_t string;
    uint32_t reserved;
} __attribute__((packed));

/* Initialize and validate Multiboot info. Returns 0 on success, -1 on failure. */
int multiboot_init(uint32_t magic, uint32_t mbi_addr);

/* Print Multiboot information (magic, bootloader, cmdline, memory) */
void multiboot_print_info(const struct multiboot_info *mbi);

/* Print Memory Map entries */
void multiboot_print_mmap(const struct multiboot_info *mbi);

/* Print boot modules */
void multiboot_print_modules(const struct multiboot_info *mbi);

#endif /* MULTIBOOT_H */
