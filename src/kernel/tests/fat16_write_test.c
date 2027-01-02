#include <stddef.h>
#include "kernel/tests/fat16_test.h"
#include "drivers/ata.h"
#include "kernel/console/printk.h"
#include "kernel/fat16.h"

#define CHECK(test) do { \
    if (!(test)) { \
        printk("[FAT16 WRITE] FAIL line %u: %s\n", (unsigned)__LINE__, #test); \
        return; \
    } \
} while (0)

/* The initial image has two identical FATs. Compare even unused entries. */
static int fats_match(const struct fat16_bpb *bpb, const struct fat16_layout *layout)
{
    static uint8_t first[ATA_SECTOR_SIZE], second[ATA_SECTOR_SIZE];
    for (uint32_t i = 0; i < bpb->sectors_per_fat; ++i) {
        uint32_t lba = layout->fat_start + i;
        if (ata_read_sector(lba, first) != ATA_OK ||
            ata_read_sector(lba + bpb->sectors_per_fat, second) != ATA_OK)
            return 0;
        for (unsigned j = 0; j < ATA_SECTOR_SIZE; ++j) {
            if (first[j] != second[j])
                return 0;
        }
    }
    return 1;
}

void fat16_run_tests(void)
{
    struct fat16_bpb bpb;
    struct fat16_layout layout;
    struct fat16_dir_entry file;
    struct fat16_entry link;
    uint32_t count;
    /* Two full clusters and a partial sector beyond occupied cluster 7. */
    static uint8_t input[4097], output[4097];
    static const uint32_t chain[] = {5, 6, 8};

    CHECK(ata_init() == ATA_OK);
    CHECK(fat16_read_bpb(&bpb) == FAT16_OK);
    CHECK(fat16_compute_layout(&bpb, &layout) == FAT16_OK);
    CHECK(bpb.fat_count == 2 && bpb.sectors_per_cluster == 4);
    CHECK(layout.data_start == 97 && layout.cluster_count == 8167);
    CHECK(fats_match(&bpb, &layout));
    CHECK(fat16_find_file(&bpb, &layout, "DATA.BIN", &file) == FAT16_OK);
    CHECK(file.first_cluster == 4 && file.size == 4096);
    CHECK(fat16_read_entry(&bpb, &layout, 4, &link) == FAT16_OK);
    CHECK(link.kind == FAT16_ENTRY_NEXT && link.value == 7);

    CHECK(fat16_create_file(&bpb, &layout, "ZERO.TXT", NULL, 0) == FAT16_OK);
    CHECK(fat16_find_file(&bpb, &layout, "ZERO.TXT", &file) == FAT16_OK);
    CHECK(file.first_cluster == 0 && file.size == 0);
    CHECK(fat16_delete_file(&bpb, &layout, "ZERO.TXT") == FAT16_OK);
    CHECK(fat16_find_file(&bpb, &layout, "ZERO.TXT", &file) == FAT16_ERR_NOT_FOUND);
    printk("[FAT16 WRITE] Empty file: PASS\n");

    for (unsigned pass = 0; pass < 2; ++pass) {
        for (unsigned i = 0; i < sizeof(input); ++i)
            input[i] = (i + pass) % 251u;
        if (pass == 0) {
            CHECK(fat16_create_file(&bpb, &layout, "WRITE.BIN", input,
                                    sizeof(input)) == FAT16_OK);
        } else {
            CHECK(fat16_write_file(&bpb, &layout, "WRITE.BIN", input,
                                   sizeof(input), &count) == FAT16_OK);
            CHECK(count == sizeof(input));
        }
        CHECK(fat16_find_file(&bpb, &layout, "WRITE.BIN", &file) == FAT16_OK);
        CHECK(file.first_cluster == chain[0] && file.size == sizeof(input));
        for (unsigned i = 0; i < 3; ++i) {
            CHECK(fat16_read_entry(&bpb, &layout, chain[i], &link) == FAT16_OK);
            if (i == 2) {
                CHECK(link.kind == FAT16_ENTRY_EOC);
            } else {
                CHECK(link.kind == FAT16_ENTRY_NEXT && link.value == chain[i + 1]);
            }
        }
        CHECK(fats_match(&bpb, &layout));
        CHECK(fat16_read_file(&bpb, &layout, "WRITE.BIN", output,
                              sizeof(output), &count) == FAT16_OK);
        CHECK(count == sizeof(input));
        for (unsigned i = 0; i < count; ++i) {
            CHECK(output[i] == input[i]);
        }
        printk("[FAT16 WRITE] %s and read back: PASS\n", pass ? "Overwrite" : "Create");
    }

    CHECK(fat16_delete_file(&bpb, &layout, "WRITE.BIN") == FAT16_OK);
    CHECK(fat16_find_file(&bpb, &layout, "WRITE.BIN", &file) == FAT16_ERR_NOT_FOUND);
    for (unsigned i = 0; i < 3; ++i) {
        CHECK(fat16_read_entry(&bpb, &layout, chain[i], &link) == FAT16_OK);
        CHECK(link.kind == FAT16_ENTRY_FREE);
    }
    CHECK(fats_match(&bpb, &layout));
    CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", output,
                          sizeof(output), &count) == FAT16_OK);
    CHECK(count == 4096);
    for (unsigned i = 0; i < count; ++i) {
        CHECK(output[i] == i % 251u);
    }
    printk("[FAT16 WRITE] Delete, FAT copies and DATA.BIN: PASS\n");
    printk("[FAT16 WRITE] SUCCESS\n");
}
