/* Houston - Physical Memory Manager (PMM) */

#include "memory/pmm.h"
#include "memory/multiboot_memory.h"
#include "../multiboot.h"
#include "../printk.h"
#include "../string.h"

#include <stdint.h>

/* --- External symbols from linker script --- */
extern char _kernel_start;
extern char _kernel_end;

/* --- Bitmap storage (in BSS) --- */
/* Usage bitmap: 1 = frame allocated, 0 = frame free */
static uint8_t pmm_usage_bitmap[PMM_BITMAP_SIZE];

/* Reservation bitmap: 1 = frame reserved, 0 = frame not reserved */
static uint8_t pmm_reservation_bitmap[PMM_BITMAP_SIZE];

/* Statistics counters */
static uint32_t pmm_used_frames = 0;

/* --- Helper functions --- */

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

/* Reserve all frames overlapping [start, start + length) */
bool pmm_reserve_region(uint64_t start, uint64_t length)
{
    uint64_t aligned_start;
    uint64_t aligned_end;
    uint32_t start_frame;
    uint32_t end_frame;
    uint32_t i;

    /* Reject zero length */
    if (length == 0) {
        return false;
    }

    /* Align start down, end up to page boundaries */
    aligned_start = align_down(start, PMM_PAGE_SIZE);
    aligned_end = align_up(start + length, PMM_PAGE_SIZE);

    /* Cut to 4 GiB boundary */
    if (aligned_start >= PMM_MAX_PHYS_ADDR) {
        return true; /* Already outside managed range */
    }
    if (aligned_end > PMM_MAX_PHYS_ADDR) {
        aligned_end = PMM_MAX_PHYS_ADDR;
    }

    /* Skip if empty after alignment */
    if (aligned_start >= aligned_end) {
        return true;
    }

    /* Convert to frame indices */
    start_frame = (uint32_t)(aligned_start / PMM_PAGE_SIZE);
    end_frame = (uint32_t)(aligned_end / PMM_PAGE_SIZE);

    /* Set reservation bits */
    for (i = start_frame; i < end_frame; i++) {
        if (i < PMM_MAX_FRAMES) {
            bitmap_set(pmm_reservation_bitmap, i);
        }
    }

    return true;
}

/* --- Public API --- */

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

    /* Validate magic number */
    if (multiboot_magic != MULTIBOOT_MAGIC) {
        printk("[PMM] ERROR: Invalid Multiboot magic 0x%08x\n", multiboot_magic);
        return false;
    }

    /* Get MBI structure */
    if (mbi_phys_addr == 0) {
        printk("[PMM] ERROR: Null MBI pointer\n");
        return false;
    }

    mbi = (struct multiboot_info *)(uintptr_t)mbi_phys_addr;

    /* Validate memory map is available */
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
    printk("[PMM] Managed frames:  %u\n", PMM_MAX_FRAMES);
    printk("[PMM] Bitmap size:     %u bytes per bitmap (%u KiB total)\n",
           PMM_BITMAP_SIZE, PMM_BITMAP_SIZE * 2 / 1024);

    /*
     * Step 1: Initialize bitmaps.
     * Reservation bitmap: 1 = reserved (cannot be allocated)
     * Usage bitmap: 0 = not allocated
     * A frame is FREE only when both bits are 0.
     */
    memset(pmm_reservation_bitmap, 0x00, PMM_BITMAP_SIZE);
    memset(pmm_usage_bitmap, 0x00, PMM_BITMAP_SIZE);
    pmm_used_frames = 0;

    /* Step 2: Parse mmap into available and reserved ranges */
    if (pmm_mmap_parse(mmap_addr, mmap_length,
                       available, &avail_count,
                       reserved, &reserved_count) != 0) {
        printk("[PMM] ERROR: Failed to parse memory map\n");
        return false;
    }

    printk("[PMM] Parsed %u available, %u reserved ranges\n",
           avail_count, reserved_count);

    /* Step 3: Mark available pages as free (clear reservation bits) */
    for (i = 0; i < avail_count; i++) {
        base = available[i].base;
        end = available[i].end;

        /* Only consider pages fully inside the range */
        aligned_start = align_up(base, PMM_PAGE_SIZE);
        aligned_end = align_down(end, PMM_PAGE_SIZE);

        if (aligned_start >= aligned_end) {
            continue;
        }

        start_frame = (uint32_t)(aligned_start / PMM_PAGE_SIZE);
        end_frame = (uint32_t)(aligned_end / PMM_PAGE_SIZE);

        for (uint32_t j = start_frame; j < end_frame; j++) {
            if (j < PMM_MAX_FRAMES) {
                bitmap_clear(pmm_reservation_bitmap, j);
            }
        }
    }

    /* Step 4: Reserve known used areas */
    /*
     * NOTE: First 1 MiB is NOT explicitly reserved here.
     * It is already part of the available range and was freed above.
     * In protected mode with GRUB, the real-mode code in low memory
     * is no longer needed, so it can be used as normal RAM.
     */

    printk("[PMM] Reserving kernel range...\n");
    pmm_reserve_region((uint64_t)(uintptr_t)&_kernel_start,
                       (uint64_t)(uintptr_t)&_kernel_end - (uint64_t)(uintptr_t)&_kernel_start);

    printk("[PMM] Reserving bitmap area...\n");
    pmm_reserve_region((uint64_t)(uintptr_t)pmm_usage_bitmap,
                       (uint64_t)PMM_BITMAP_SIZE * 2);

    printk("[PMM] Reserving MBI structure...\n");
    pmm_reserve_region(mbi_phys_addr, sizeof(struct multiboot_info));

    printk("[PMM] Reserving mmap buffer...\n");
    pmm_reserve_region(mmap_addr, mmap_length);

    /* Reserve command line if present */
    if (mbi->flags & MULTIBOOT_INFO_CMDLINE && mbi->cmdline != 0) {
        const char *cmdline = (const char *)(uintptr_t)mbi->cmdline;
        uint32_t cmdline_len = 0;
        while (cmdline[cmdline_len] != '\0' && cmdline_len < 4096) {
            cmdline_len++;
        }
        if (cmdline_len > 0) {
            printk("[PMM] Reserving command line at 0x%08x (%u bytes)\n",
                   mbi->cmdline, cmdline_len);
            pmm_reserve_region(mbi->cmdline, cmdline_len);
        }
    }

    /* Reserve bootloader name if present */
    if (mbi->flags & MULTIBOOT_INFO_BOOT_LOADER && mbi->boot_loader_name != 0) {
        const char *name = (const char *)(uintptr_t)mbi->boot_loader_name;
        uint32_t name_len = 0;
        while (name[name_len] != '\0' && name_len < 256) {
            name_len++;
        }
        if (name_len > 0) {
            printk("[PMM] Reserving bootloader name at 0x%08x (%u bytes)\n",
                   mbi->boot_loader_name, name_len);
            pmm_reserve_region(mbi->boot_loader_name, name_len);
        }
    }

    /* Reserve each Multiboot module */
    if (mbi->flags & MULTIBOOT_INFO_MODS && mbi->mods_count > 0) {
        const struct multiboot_module *mods =
            (const struct multiboot_module *)(uintptr_t)mbi->mods_addr;
        uint32_t j;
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

    /* Recalculate used frames after all reservations */
    pmm_used_frames = 0;
    for (uint32_t j = 0; j < PMM_MAX_FRAMES; j++) {
        if (bitmap_test(pmm_usage_bitmap, j) ||
            bitmap_test(pmm_reservation_bitmap, j)) {
            pmm_used_frames++;
        }
    }

    printk("[PMM] Used frames:     %u\n", pmm_used_frames);
    printk("[PMM] Free frames:     %u\n", PMM_MAX_FRAMES - pmm_used_frames);
    printk("[PMM] Initialization successful\n");

    return true;
}

uint32_t pmm_alloc_frame(void)
{
    uint32_t i;

    /* Find first free frame (usage==0 && reservation==0) */
    for (i = 0; i < PMM_MAX_FRAMES; i++) {
        if (!bitmap_test(pmm_usage_bitmap, i) &&
            !bitmap_test(pmm_reservation_bitmap, i)) {
            bitmap_set(pmm_usage_bitmap, i);
            pmm_used_frames++;
            return i * PMM_PAGE_SIZE;
        }
    }

    /* No free frames available */
    return PMM_INVALID_FRAME;
}

bool pmm_free_frame(uint32_t physical_address)
{
    uint32_t frame_index;

    /* Check alignment */
    if (physical_address % PMM_PAGE_SIZE != 0) {
        printk("[PMM] ERROR: Frame not page-aligned: 0x%08x\n", physical_address);
        return false;
    }

    /* physical_address is uint32_t, so it's always < 4 GiB */
    frame_index = physical_address / PMM_PAGE_SIZE;

    /* Check if frame is allocated */
    if (!bitmap_test(pmm_usage_bitmap, frame_index)) {
        printk("[PMM] ERROR: Frame not allocated (double free?): 0x%08x\n",
               physical_address);
        return false;
    }

    /* Check if frame is reserved (cannot free reserved frames) */
    if (bitmap_test(pmm_reservation_bitmap, frame_index)) {
        printk("[PMM] ERROR: Cannot free reserved frame: 0x%08x\n",
               physical_address);
        return false;
    }

    /* Free the frame */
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
