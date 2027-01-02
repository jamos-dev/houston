#include <stddef.h>
#include "kernel/tests/fat16_test.h"
#include "drivers/ata.h"
#include "kernel/console/printk.h"
#include "kernel/fat16.h"
#include "lib/string.h"

#define CHECK(test) do { \
    if (!(test)) { \
        printk("[FAT16 ERROR] FAIL line %u: %s\n", (unsigned)__LINE__, #test); \
        return; \
    } \
} while (0)

/* DATA.BIN occupies clusters 4 and 7 in the first sector of each FAT. */
struct fault {
    const char *name;
    uint16_t cluster;
    uint16_t value;
    int second_only;
    enum fat16_result expected;
};

static const struct fault faults[] = {
    {"Free link", 4, 0, 0, FAT16_ERR_INVALID_LINK},
    {"Bad cluster", 4, 0xfff7, 0, FAT16_ERR_INVALID_LINK},
    {"Early EOC", 4, 0xffff, 0, FAT16_ERR_CHAIN_SHORT},
    {"Cycle 4-7-4", 7, 4, 0, FAT16_ERR_CHAIN_LONG},
    {"FAT mismatch", 7, 0, 1, FAT16_ERR_FAT_MISMATCH},
};

static const struct fault *active;
static uint32_t first_fat, second_fat;
static unsigned writes;

enum ata_result __real_ata_read_sector(uint32_t lba, void *buffer);

enum ata_result __wrap_ata_read_sector(uint32_t lba, void *buffer)
{
    enum ata_result result = __real_ata_read_sector(lba, buffer);
    if (result == ATA_OK && active &&
        (lba == second_fat || (lba == first_fat && !active->second_only))) {
        /* Change only the little-endian word in the caller's sector copy. */
        uint8_t *word = (uint8_t *)buffer + 2u * active->cluster;
        word[0] = (uint8_t)active->value;
        word[1] = (uint8_t)(active->value >> 8);
    }
    return result;
}

enum ata_result __wrap_ata_write_sector(uint32_t lba, const void *buffer)
{
    (void)lba;
    (void)buffer;
    ++writes;
    return ATA_ERR_COMMAND_FAILED;
}

void fat16_run_tests(void)
{
    struct fat16_bpb bpb;
    struct fat16_layout layout;
    static uint8_t data[4096];
    uint32_t count;
    CHECK(ata_init() == ATA_OK);
    CHECK(fat16_read_bpb(&bpb) == FAT16_OK);
    CHECK(fat16_compute_layout(&bpb, &layout) == FAT16_OK);
    CHECK(bpb.fat_count == 2 && bpb.sectors_per_cluster == 4);
    first_fat = layout.fat_start;
    second_fat = first_fat + bpb.sectors_per_fat;
    CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", data, sizeof(data), &count)
          == FAT16_OK);
    CHECK(count == sizeof(data));

    CHECK(fat16_read_file(&bpb, &layout, "MISSING.TXT", data, sizeof(data), &count)
          == FAT16_ERR_NOT_FOUND);
    CHECK(count == 0);
    CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", data, sizeof(data) - 1, &count)
          == FAT16_ERR_BUFFER_TOO_SMALL);
    CHECK(count == 0);
    CHECK(fat16_create_file(&bpb, &layout, "data.bin", NULL, 0)
          == FAT16_ERR_NAME_EXISTS);
    CHECK(fat16_create_file(&bpb, &layout, "A/B.TXT", NULL, 0)
          == FAT16_ERR_INVALID_NAME);
    CHECK(fat16_create_file(&bpb, &layout, "TOOLONG99.TXT", NULL, 0)
          == FAT16_ERR_INVALID_NAME);
    CHECK(fat16_write_file(&bpb, &layout, "DATA.BIN", data, sizeof(data) - 1, &count)
          == FAT16_ERR_SIZE_MISMATCH);
    CHECK(count == 0 && writes == 0);
    printk("[FAT16 ERROR] Names and sizes: PASS\n");

    for (unsigned i = 0; i < sizeof(faults) / sizeof(faults[0]); ++i) {
        active = &faults[i];
        memset(data, 0xff, sizeof(data));
        CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", data, sizeof(data), &count)
              == active->expected);
        CHECK(count == 0);
        for (unsigned j = 0; j < sizeof(data); ++j) {
            CHECK(data[j] == 0xff);
        }
        CHECK(fat16_write_file(&bpb, &layout, "DATA.BIN", data, sizeof(data), &count)
              == active->expected);
        CHECK(count == 0 && writes == 0);
        CHECK(fat16_delete_file(&bpb, &layout, "DATA.BIN") == active->expected);
        CHECK(writes == 0);
        printk("[FAT16 ERROR] %s: PASS\n", active->name);
    }
    active = NULL;
    CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", data, sizeof(data), &count)
          == FAT16_OK);
    CHECK(count == sizeof(data));
    for (unsigned i = 0; i < count; ++i) {
        CHECK(data[i] == i % 251u);
    }
    CHECK(writes == 0);
    printk("[FAT16 ERROR] Write attempts: %u\n", writes);
    printk("[FAT16 ERROR] SUCCESS\n");
}
