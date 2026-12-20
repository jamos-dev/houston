/* Houston - Physical Memory Manager (PMM) */

#include "kernel/memory/pmm.h"
#include "kernel/memory/multiboot_memory.h"
#include "kernel/boot/multiboot.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

#include <stdint.h>

extern char _kernel_start;
extern char _kernel_end;
extern char _boot_stack_pointer;

static uint8_t pmm_usage_bitmap[PMM_BITMAP_SIZE];
static uint8_t pmm_reservation_bitmap[PMM_BITMAP_SIZE];
/* Count the union of reserved and allocated frames. */
static uint32_t pmm_used_frames = 0;

static inline void bitmap_set(uint8_t *bitmap, uint32_t frame_index)
{
    bitmap[frame_index / 8] |= (1u << (frame_index % 8));
}

static inline void bitmap_clear(uint8_t *bitmap, uint32_t frame_index)
{
    bitmap[frame_index / 8] &= ~(1u << (frame_index % 8));
}

static inline bool bitmap_test(const uint8_t *bitmap, uint32_t frame_index)
{
    return (bitmap[frame_index / 8] >> (frame_index % 8)) & 1u;
}

static inline uint64_t align_up(uint64_t value, uint64_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

static inline uint64_t align_down(uint64_t value, uint64_t alignment)
{
    return value & ~(alignment - 1);
}

bool pmm_reserve_region(uint64_t start, uint64_t length)
{
    if (!length || start >= PMM_MAX_PHYS_ADDR) {
        return false;
    }
    if (length > PMM_MAX_PHYS_ADDR - start) {
        length = PMM_MAX_PHYS_ADDR - start;
    }

    uint64_t end = align_up(start + length, PMM_PAGE_SIZE);
    uint32_t start_frame = align_down(start, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    uint32_t end_frame = end / PMM_PAGE_SIZE;

    for (uint32_t i = start_frame; i < end_frame; i++) {
        if (!bitmap_test(pmm_reservation_bitmap, i) &&
            !bitmap_test(pmm_usage_bitmap, i)) {
            pmm_used_frames++;
        }
        bitmap_set(pmm_reservation_bitmap, i);
    }

    return true;
}

bool pmm_init(uint32_t multiboot_magic, uint32_t mbi_phys_addr)
{
    struct multiboot_info *mbi;
    struct pmm_range available[PMM_MAX_RANGES];
    struct pmm_range reserved[PMM_MAX_RANGES];
    uint32_t avail_count = 0;
    uint32_t reserved_count = 0;
    uint32_t i;
    uint32_t mmap_addr;
    uint32_t mmap_length;
    uint32_t start_frame;
    uint32_t end_frame;
    uint64_t base;
    uint64_t end;
    uint64_t aligned_start;
    uint64_t aligned_end;

    printk("[PMM] Initializing Physical Memory Manager\n");

    if (multiboot_magic != MULTIBOOT_MAGIC) {
        printk("[PMM] ERROR: Invalid Multiboot magic 0x%08x\n", multiboot_magic);
        return false;
    }

    if (mbi_phys_addr == 0) {
        printk("[PMM] ERROR: Null MBI pointer\n");
        return false;
    }

    mbi = (struct multiboot_info *)(uintptr_t)mbi_phys_addr;

    if (!(mbi->flags & MULTIBOOT_INFO_MEM_MAP)) {
        printk("[PMM] ERROR: Memory map not available (flag not set)\n");
        return false;
    }

    mmap_addr = mbi->mmap_addr;
    mmap_length = mbi->mmap_length;

    if (mmap_addr == 0) {
        printk("[PMM] ERROR: mmap_addr is null\n");
        return false;
    }

    if (mmap_length == 0) {
        printk("[PMM] ERROR: mmap_length is zero\n");
        return false;
    }

    printk("[PMM] Page size:       %u bytes\n", PMM_PAGE_SIZE);
    printk("[PMM] Bitmap capacity: %u frames\n", (uint32_t)PMM_MAX_FRAMES);
    printk("[PMM] Bitmap size:     %u bytes per bitmap (%u KiB total)\n",
           (uint32_t)PMM_BITMAP_SIZE, (uint32_t)(PMM_BITMAP_SIZE * 2 / 1024));

    memset(pmm_usage_bitmap, 0x00, PMM_BITMAP_SIZE);
    memset(pmm_reservation_bitmap, 0xFF, PMM_BITMAP_SIZE);
    pmm_used_frames = PMM_MAX_FRAMES;

    if (pmm_mmap_parse(mmap_addr, mmap_length,
                       available, &avail_count,
                       reserved, &reserved_count) != 0) {
        printk("[PMM] ERROR: Failed to parse memory map\n");
        return false;
    }

    printk("[PMM] Parsed %u available, %u reserved ranges\n",
           avail_count, reserved_count);

    for (i = 0; i < avail_count; i++) {
        base = available[i].base;
        end = available[i].end;

        aligned_start = align_up(base, PMM_PAGE_SIZE);
        aligned_end = align_down(end, PMM_PAGE_SIZE);

        if (aligned_start >= aligned_end) {
            continue;
        }

        start_frame = (uint32_t)(aligned_start / PMM_PAGE_SIZE);
        end_frame = (uint32_t)(aligned_end / PMM_PAGE_SIZE);

        for (uint32_t j = start_frame; j < end_frame; j++) {
            if (bitmap_test(pmm_reservation_bitmap, j)) {
                bitmap_clear(pmm_reservation_bitmap, j);
                pmm_used_frames--;
            }
        }
    }

    /* Reserved ranges override available ranges in any map order. */
    for (i = 0; i < reserved_count; i++) {
        pmm_reserve_region(reserved[i].base, reserved[i].end - reserved[i].base);
    }

    printk("[PMM] Reserving first MiB, kernel and boot stack...\n");
    pmm_reserve_region(0, 0x00100000ULL);
    pmm_reserve_region((uintptr_t)&_kernel_start,
                       (uint64_t)(uintptr_t)&_kernel_end - (uintptr_t)&_kernel_start);
    pmm_reserve_region((uintptr_t)&_kernel_end,
                       (uint64_t)(uintptr_t)&_boot_stack_pointer - (uintptr_t)&_kernel_end);

    pmm_reserve_region((uintptr_t)pmm_usage_bitmap, sizeof(pmm_usage_bitmap));
    pmm_reserve_region((uintptr_t)pmm_reservation_bitmap, sizeof(pmm_reservation_bitmap));

    printk("[PMM] Reserving MBI structure...\n");
    pmm_reserve_region(mbi_phys_addr, sizeof(struct multiboot_info));

    printk("[PMM] Reserving mmap buffer...\n");
    pmm_reserve_region(mmap_addr, mmap_length);

    if (mbi->flags & MULTIBOOT_INFO_CMDLINE && mbi->cmdline != 0) {
        const char *cmdline = (const char *)(uintptr_t)mbi->cmdline;
        uint32_t cmdline_len = 0;
        while (cmdline_len < 4096 && cmdline[cmdline_len] != '\0') {
            cmdline_len++;
        }
        if (cmdline_len < 4096) {
            cmdline_len++; /* Include the string terminator. */
        }
        printk("[PMM] Reserving command line at 0x%08x (%u bytes)\n",
               mbi->cmdline, cmdline_len);
        pmm_reserve_region(mbi->cmdline, cmdline_len);
    }

    if (mbi->flags & MULTIBOOT_INFO_BOOT_LOADER && mbi->boot_loader_name != 0) {
        const char *name = (const char *)(uintptr_t)mbi->boot_loader_name;
        uint32_t name_len = 0;
        while (name_len < 256 && name[name_len] != '\0') {
            name_len++;
        }
        if (name_len < 256) {
            name_len++; /* Include the string terminator. */
        }
        printk("[PMM] Reserving bootloader name at 0x%08x (%u bytes)\n",
               mbi->boot_loader_name, name_len);
        pmm_reserve_region(mbi->boot_loader_name, name_len);
    }

    if (mbi->flags & MULTIBOOT_INFO_MODS && mbi->mods_count > 0) {
        const struct multiboot_module *mods =
            (const struct multiboot_module *)(uintptr_t)mbi->mods_addr;
        uint32_t j;
        pmm_reserve_region(mbi->mods_addr, (uint64_t)mbi->mods_count * sizeof(*mods));
        for (j = 0; j < mbi->mods_count; j++) {
            uint32_t mod_start = mods[j].mod_start;
            uint32_t mod_end = mods[j].mod_end;
            if (mod_end >= mod_start && mod_end - mod_start > 0) {
                printk("[PMM] Reserving module [%u]: 0x%08x - 0x%08x\n",
                       j, mod_start, mod_end);
                pmm_reserve_region(mod_start, mod_end - mod_start);
            }
        }
    }

    /* No frames have been allocated yet. */
    printk("[PMM] Reserved/unavailable: %u\n", pmm_used_frames);
    printk("[PMM] Allocated frames:     0\n");
    printk("[PMM] Free frames:          %u\n", pmm_get_free_frames());
    printk("[PMM] Initialization successful\n");

    return true;
}

uint32_t pmm_alloc_frame(void)
{
    uint32_t i;

    for (i = 0; i < PMM_MAX_FRAMES; i++) {
        if (!bitmap_test(pmm_usage_bitmap, i) &&
            !bitmap_test(pmm_reservation_bitmap, i)) {
            bitmap_set(pmm_usage_bitmap, i);
            pmm_used_frames++;
            return i * PMM_PAGE_SIZE;
        }
    }

    return PMM_INVALID_FRAME;
}

bool pmm_free_frame(uint32_t physical_address)
{
    uint32_t frame_index;

    if (physical_address % PMM_PAGE_SIZE != 0) {
        printk("[PMM] ERROR: Frame not page-aligned: 0x%08x\n", physical_address);
        return false;
    }

    frame_index = physical_address / PMM_PAGE_SIZE;

    if (!bitmap_test(pmm_usage_bitmap, frame_index)) {
        printk("[PMM] ERROR: Frame not allocated (double free?): 0x%08x\n",
               physical_address);
        return false;
    }

    if (bitmap_test(pmm_reservation_bitmap, frame_index)) {
        printk("[PMM] ERROR: Cannot free reserved frame: 0x%08x\n",
               physical_address);
        return false;
    }

    bitmap_clear(pmm_usage_bitmap, frame_index);
    pmm_used_frames--;

    return true;
}

uint32_t pmm_get_total_frames(void)
{
    return PMM_MAX_FRAMES;
}

uint32_t pmm_get_used_frames(void)
{
    return pmm_used_frames;
}

uint32_t pmm_get_free_frames(void)
{
    return PMM_MAX_FRAMES - pmm_used_frames;
}
