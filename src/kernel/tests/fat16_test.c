#include <stddef.h>
#include "kernel/tests/fat16_test.h"
#include "drivers/ata.h"
#include "kernel/console/printk.h"
#include "kernel/fat16.h"
#include "lib/string.h"

#define CHECK(test) do { \
    if (!(test)) { \
        printk("[FAT16 TEST] FAIL line %u: %s\n", (unsigned)__LINE__, #test); \
        return; \
    } \
} while (0)

void fat16_run_tests(void)
{
    struct fat16_bpb bpb;
    struct fat16_layout layout;
    struct fat16_dir_entry file;
    struct fat16_entry link;
    uint32_t count;
    /* Keep the two-cluster buffer off the boot stack. */
    static uint8_t data[4096];
    static const char hello[] = "Hello, Houston!";
    static const char readme[] = "Try fat info, fat ls and fat cat HELLO.TXT\n";

    CHECK(ata_init() == ATA_OK);
    CHECK(fat16_read_bpb(&bpb) == FAT16_OK);
    CHECK(fat16_compute_layout(&bpb, &layout) == FAT16_OK);
    CHECK(bpb.bytes_per_sector == 512 && bpb.sectors_per_cluster == 4);

    CHECK(fat16_read_file(&bpb, &layout, "HELLO.TXT", data,
                          sizeof(hello) - 1, &count) == FAT16_OK);
    CHECK(count == sizeof(hello) - 1 && !strncmp((char *)data, hello, count));
    printk("[FAT16 TEST] HELLO.TXT: PASS\n");

    CHECK(fat16_read_file(&bpb, &layout, "README.TXT", data,
                          sizeof(data), &count) == FAT16_OK);
    CHECK(count == sizeof(readme) - 1 && !strncmp((char *)data, readme, count));
    printk("[FAT16 TEST] README.TXT: PASS\n");

    CHECK(fat16_read_file(&bpb, &layout, "EMPTY.TXT", NULL, 0, &count) == FAT16_OK);
    CHECK(count == 0);
    printk("[FAT16 TEST] EMPTY.TXT: PASS\n");

    CHECK(fat16_find_file(&bpb, &layout, "DATA.BIN", &file) == FAT16_OK);
    CHECK(file.first_cluster == 4);
    CHECK(fat16_read_entry(&bpb, &layout, file.first_cluster, &link) == FAT16_OK);
    CHECK(link.kind == FAT16_ENTRY_NEXT && link.value == 7);
    CHECK(fat16_read_file(&bpb, &layout, "DATA.BIN", data,
                          sizeof(data), &count) == FAT16_OK);
    CHECK(count == sizeof(data));
    /* Match the generator's pattern across the non-contiguous link. */
    for (uint32_t i = 0; i < count; ++i) {
        if (data[i] != i % 251u) {
            printk("[FAT16 TEST] FAIL DATA.BIN offset %u\n", i);
            return;
        }
    }
    printk("[FAT16 TEST] DATA.BIN: PASS (4096 bytes)\n");
    printk("[FAT16 TEST] SUCCESS\n");
}
