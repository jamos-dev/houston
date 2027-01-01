#include "kernel/tests/fs_test.h"
#include "arch/i386/cpu.h"
#include "kernel/console/printk.h"
#include "kernel/fs.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "kernel/ramfs.h"
#include "lib/string.h"

static unsigned passed;
static unsigned allocations;
static bool fail_next;
static uint32_t initial_frames;
static uint8_t input[RAMFS_FILE_MAX_SIZE + 1];
static uint8_t output[RAMFS_FILE_MAX_SIZE];

void *__real_kmalloc(size_t size);

void *__wrap_kmalloc(size_t size)
{
    ++allocations;
    if (fail_next) {
        fail_next = false;
        return NULL;
    }
    return __real_kmalloc(size);
}

#define CHECK(test) do { \
    if (!(test)) { \
        printk("[FS TEST] FAIL group %u line %u: %s\n", \
               passed + 1, (unsigned)__LINE__, #test); \
        return; \
    } \
} while (0)

/* Sample IF immediately after the call and resume the test with IRQs off. */
#define EXPECT_IF(enabled, call, expected) do { \
    if (enabled) cpu_interrupts_enable(); \
    enum fs_result result = (call); \
    uint32_t flags = cpu_interrupts_save(); \
    CHECK(((flags & EFLAGS_IF) != 0) == (enabled)); \
    CHECK(result == (expected)); \
} while (0)

static void pass(const char *label)
{
    printk("[FS TEST] %u. %s: PASS\n", ++passed, label);
}

static bool same_bytes(const void *a, const void *b, size_t count)
{
    const uint8_t *left = a;
    const uint8_t *right = b;
    for (size_t i = 0; i < count; ++i) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

/* Static root excluded. Each 140-byte directory uses 144 aligned bytes. */
static bool only_directories(size_t count)
{
    heap_stats_t stats;
    return ramfs_memory_used() == count * sizeof(struct ramfs_dir) &&
           pmm_get_free_frames() == initial_frames && heap_get_stats(&stats) &&
           stats.used_bytes == count * 144u &&
           stats.block_count - stats.free_block_count == count;
}

void fs_run_tests(void)
{
    initial_frames = pmm_get_free_frames();
    for (size_t i = 0; i < sizeof(input); ++i) {
        input[i] = (uint8_t)i;
    }
    const char *invalid[] = {"", "home", "//", "/a/", "/a//b", "/.", "/a/..", "/a b", "/\x80"};
    CHECK(fs_validate_path(NULL) == FS_ERR_INVALID_ARGUMENT);
    CHECK(fs_validate_path("/") == FS_OK && fs_validate_path("/.config/a-1_B") == FS_OK);
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        CHECK(fs_validate_path(invalid[i]) == FS_ERR_INVALID_PATH);
    }
    pass("Path syntax");

    char path[FS_PATH_MAX + 2];
    memset(path, 'x', sizeof(path));
    path[0] = '/';
    path[33] = 0;
    CHECK(fs_validate_path(path) == FS_ERR_INVALID_PATH);
    path[32] = 0;
    CHECK(fs_validate_path(path) == FS_OK);
    for (size_t i = 0; i < sizeof(path); ++i) {
        path[i] = i % 32 == 0 ? '/' : 'x';
    }
    CHECK(fs_validate_path(path) == FS_ERR_INVALID_PATH);
    path[288] = 0;
    CHECK(fs_validate_path(path) == FS_OK);
    path[287] = 0;
    CHECK(fs_validate_path(path) == FS_OK);
    path[287] = '/';
    path[288] = 'z';
    path[289] = 0;
    CHECK(fs_validate_path(path) == FS_ERR_INVALID_PATH);
    pass("Name and path boundaries");

    size_t n = SIZE_MAX;
    struct fs_entry entry = {"marker", FS_ENTRY_FILE, 99};
    CHECK(fs_create("/x") == FS_ERR_INVALID_ARGUMENT);
    CHECK(fs_read("/", 0, output, 1, &n) == FS_ERR_INVALID_ARGUMENT && !n);
    CHECK(fs_get_entry("/", 0, &entry) == FS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_init() && only_directories(0));
    CHECK(fs_get_entry("/", 0, &entry) == FS_END);
    pass("Initialization and empty root");

    /* Both iterations keep the directories and remove the temporary file. */
    for (unsigned mode = 0; mode < 2; ++mode) {
        bool on = mode != 0;
        const char *dir = on ? "/b" : "/a";
        const char *sub = on ? "/b/docs" : "/a/docs";
        const char *file = on ? "/b/docs/n" : "/a/docs/n";
        EXPECT_IF(on, fs_validate_path(file), FS_OK);
        EXPECT_IF(on, fs_mkdir(dir), FS_OK);
        EXPECT_IF(on, fs_mkdir(sub), FS_OK);
        EXPECT_IF(on, fs_create(file), FS_OK);
        EXPECT_IF(on, fs_write(file, 0, "abcd", 4, &n), FS_OK);
        CHECK(n == 4);
        EXPECT_IF(on, fs_read(file, 0, output, 4, &n), FS_OK);
        CHECK(n == 4 && same_bytes(output, "abcd", 4));
        EXPECT_IF(on, fs_write(file, 1, "XY", 2, &n), FS_OK);
        EXPECT_IF(on, fs_read(file, 0, output, 4, &n), FS_OK);
        CHECK(n == 4 && same_bytes(output, "aXYd", 4));
        EXPECT_IF(on, fs_get_entry(sub, 0, &entry), FS_OK);
        CHECK(entry.type == FS_ENTRY_FILE && entry.size == 4 && !strncmp(entry.name, "n", 2));
        EXPECT_IF(on, fs_mkdir(file), FS_ERR_EXISTS);
        EXPECT_IF(on, fs_create(sub), FS_ERR_EXISTS);
        EXPECT_IF(on, fs_read(sub, 0, output, 1, &n), FS_ERR_IS_DIRECTORY);
        CHECK(!n);
        EXPECT_IF(on, fs_write("/", 0, NULL, 0, &n), FS_ERR_IS_DIRECTORY);
        EXPECT_IF(on, fs_remove(file), FS_OK);
        EXPECT_IF(on, fs_remove(file), FS_ERR_NOT_FOUND);
        EXPECT_IF(on, fs_get_entry(sub, 0, &entry), FS_END);
        EXPECT_IF(on, fs_get_entry(file, 0, &entry), FS_ERR_NOT_FOUND);
        CHECK(only_directories(2 * (mode + 1)));
        pass(on ? "Nested lifecycle IF=1" : "Nested lifecycle IF=0");
    }

    CHECK(fs_create("/") == FS_ERR_EXISTS && fs_mkdir("/") == FS_ERR_EXISTS);
    CHECK(fs_remove("/") == FS_ERR_IS_DIRECTORY && fs_remove("/a") == FS_ERR_IS_DIRECTORY);
    CHECK(fs_create("/missing/x") == FS_ERR_NOT_FOUND);
    CHECK(fs_mkdir("/a//x") == FS_ERR_INVALID_PATH);
    CHECK(fs_write("/missing", 0, NULL, 0, &n) == FS_ERR_NOT_FOUND && !n);
    CHECK(fs_create("/data") == FS_OK);
    CHECK(fs_mkdir("/data/x") == FS_ERR_NOT_DIRECTORY);
    CHECK(fs_get_entry("/data", 0, &entry) == FS_ERR_NOT_DIRECTORY);
    pass("Resolution errors and conflicts");

    CHECK(fs_read("/data", 0, output, 1, &n) == FS_OK && !n);
    CHECK(fs_read("/data", SIZE_MAX, NULL, 0, &n) == FS_OK && !n);
    CHECK(fs_write("/data", SIZE_MAX, NULL, 0, &n) == FS_OK && !n);
    CHECK(fs_read("/data", 0, NULL, 1, &n) == FS_ERR_INVALID_ARGUMENT && !n);
    CHECK(fs_write("/data", 0, input, 1, NULL) == FS_ERR_INVALID_ARGUMENT);
    CHECK(fs_read("/data", 0, output, 1, NULL) == FS_ERR_INVALID_ARGUMENT);
    pass("Empty file and buffer contracts");

    CHECK(fs_write("/data", 0, "abc", 3, &n) == FS_OK && n == 3);
    CHECK(fs_write("/data", 3, "d", 1, &n) == FS_OK && n == 1);
    CHECK(fs_write("/data", 7, input, 9, &n) == FS_OK && n == 9);
    CHECK(fs_read("/data", 0, output, SIZE_MAX, &n) == FS_OK && n == 16);
    CHECK(same_bytes(output, "abcd\0\0\0", 7) && same_bytes(output + 7, input, 9));
    CHECK(fs_read("/data", 14, output, 10, &n) == FS_OK && n == 2);
    CHECK(output[0] == 7 && output[1] == 8);
    CHECK(fs_read("/data", 16, output, 1, &n) == FS_OK && !n);
    CHECK(fs_read("/data", SIZE_MAX, output, 1, &n) == FS_OK && !n);
    pass("Append, gaps, partial reads and EOF");

    size_t usage = ramfs_memory_used();
    fail_next = true;
    EXPECT_IF(true, fs_write("/data", 15, "XY", 2, &n), FS_ERR_NO_MEMORY);
    CHECK(!fail_next && !n && ramfs_memory_used() == usage);
    CHECK(fs_read("/data", 0, output, sizeof(output), &n) == FS_OK && n == 16);
    CHECK(same_bytes(output, "abcd\0\0\0", 7) && same_bytes(output + 7, input, 9));
    pass("Heap failure preserves data");

    CHECK(fs_write("/data", 0, input, 4095, &n) == FS_OK && n == 4095);
    CHECK(fs_write("/data", 0, input, 4096, &n) == FS_OK && n == 4096);
    CHECK(fs_write("/data", 0, input, 4097, &n) == FS_ERR_FILE_TOO_LARGE && !n);
    CHECK(fs_write("/data", SIZE_MAX, input, 1, &n) == FS_ERR_FILE_TOO_LARGE && !n);
    CHECK(fs_write("/data", 1, input, SIZE_MAX, &n) == FS_ERR_FILE_TOO_LARGE && !n);
    CHECK(fs_read("/data", 0, output, sizeof(output), &n) == FS_OK && n == sizeof(output));
    CHECK(same_bytes(input, output, n));
    CHECK(fs_remove("/data") == FS_OK && only_directories(4));
    pass("Binary I/O and size limits");

    /* /a/docs is already at depth two. */
    char deep[] = "/a/docs/x/x/x/x/x/x/f";
    for (size_t end = 9; end < sizeof(deep) - 1; end += 2) {
        deep[end] = 0;
        CHECK(fs_mkdir(deep) == FS_OK);
        deep[end] = '/';
    }
    CHECK(fs_mkdir(deep) == FS_ERR_DEPTH_LIMIT);
    CHECK(fs_create(deep) == FS_OK && fs_remove(deep) == FS_OK);
    CHECK(only_directories(10));
    pass("Maximum directory depth");

    /* Seven full buffers fit. An eighth exceeds the 32 KiB RAMFS budget. */
    char file[] = "/f0";
    for (unsigned i = 0; i < 8; ++i) {
        file[2] = '0' + i;
        CHECK(fs_create(file) == FS_OK);
        if (i < 7) {
            CHECK(fs_write(file, 0, input, 4096, &n) == FS_OK && n == 4096);
        }
    }
    unsigned calls = allocations;
    usage = ramfs_memory_used();
    CHECK(fs_write(file, 0, input, 4096, &n) == FS_ERR_NO_MEMORY && !n);
    CHECK(allocations == calls && ramfs_memory_used() == usage);
    CHECK(fs_read(file, 0, output, 1, &n) == FS_OK && !n);
    for (unsigned i = 0; i < 8; ++i) {
        file[2] = '0' + i;
        CHECK(fs_remove(file) == FS_OK);
    }
    CHECK(only_directories(10));
    pass("RAMFS budget rejection before heap allocation");

    const char *dirs[] = {"/a", "/b", "/c", "/d", "/e", "/f", "/g", "/h"};
    for (size_t i = 2; i < RAMFS_MAX_DIRS; ++i) {
        CHECK(fs_mkdir(dirs[i]) == FS_OK);
    }
    CHECK(fs_mkdir("/extra") == FS_ERR_DIR_FULL && only_directories(16));
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        file[2] = 'A' + i;
        CHECK(fs_create(file) == FS_OK);
    }
    CHECK(fs_create("/extra") == FS_ERR_DIR_FULL);
    CHECK(fs_write("/fA", 0, input, 7, &n) == FS_OK && n == 7);
    calls = allocations;
    usage = ramfs_memory_used();
    for (size_t i = 0; i < 24; ++i) {
        CHECK(fs_get_entry("/", i, &entry) == FS_OK);
        if (i < RAMFS_MAX_DIRS) {
            CHECK(entry.type == FS_ENTRY_DIR && !entry.size);
            CHECK(!strncmp(entry.name, dirs[i] + 1, sizeof(entry.name)));
        } else {
            file[2] = 'A' + i - RAMFS_MAX_DIRS;
            CHECK(entry.type == FS_ENTRY_FILE && entry.size == (i == 8 ? 7u : 0u));
            CHECK(!strncmp(entry.name, file + 1, sizeof(entry.name)));
        }
    }
    CHECK(calls == allocations && usage == ramfs_memory_used());
    pass("All 24 directory entries");

    struct fs_entry saved = entry;
    CHECK(fs_get_entry("/", 24, &entry) == FS_END);
    CHECK(fs_get_entry("/", SIZE_MAX, &entry) == FS_END);
    CHECK(fs_get_entry("/missing", 0, &entry) == FS_ERR_NOT_FOUND);
    CHECK(fs_get_entry("/fA", 0, &entry) == FS_ERR_NOT_DIRECTORY);
    CHECK(fs_get_entry(NULL, 0, &entry) == FS_ERR_INVALID_ARGUMENT);
    CHECK(fs_get_entry("/", 0, NULL) == FS_ERR_INVALID_ARGUMENT);
    CHECK(same_bytes(&entry, &saved, sizeof(entry)));
    pass("End of list and unchanged output");

    CHECK(fs_get_entry("/", 8, &entry) == FS_OK);
    CHECK(fs_remove("/fA") == FS_OK && fs_create("/other") == FS_OK);
    CHECK(!strncmp(entry.name, "fA", 3) && entry.size == 7 && entry.type == FS_ENTRY_FILE);
    CHECK(fs_get_entry("/", 8, &entry) == FS_OK && !strncmp(entry.name, "fB", 3));
    CHECK(fs_get_entry("/", 23, &entry) == FS_OK && !strncmp(entry.name, "other", 6));
    CHECK(fs_remove("/other") == FS_OK);
    for (size_t i = 1; i < RAMFS_MAX_FILES; ++i) {
        file[2] = 'A' + i;
        CHECK(fs_remove(file) == FS_OK);
    }
    CHECK(only_directories(16));
    pass("Snapshot lifetime and index changes");

    for (unsigned i = 0; i < 64; ++i) {
        size_t length = i % 2 ? 4096 : 100;
        CHECK(fs_create("/cycle") == FS_OK);
        CHECK(fs_write("/cycle", 0, input, length, &n) == FS_OK && n == length);
        CHECK(fs_read("/cycle", 0, output, length, &n) == FS_OK && n == length);
        CHECK(same_bytes(input, output, length));
        CHECK(fs_remove("/cycle") == FS_OK && only_directories(16));
    }
    pass("64 file lifecycles and memory reclamation");

    printk("[FS TEST] Memory used: %u bytes\n", ramfs_memory_used());
    printk("[FS TEST] Frame leak: %u\n", initial_frames - pmm_get_free_frames());
    printk("[FS TEST] Passed: %u/16\n", passed);
    CHECK(passed == 16);
    printk("[FS TEST] SUCCESS\n");
}
