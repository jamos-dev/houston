#include "kernel/tests/ramfs_test.h"
#include "kernel/ramfs.h"
#include "kernel/console/printk.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/pmm.h"
#include "lib/string.h"

static bool fail_next;
static unsigned allocation_calls;

void *__real_kmalloc(size_t size);

void *__wrap_kmalloc(size_t size)
{
    ++allocation_calls;
    if (fail_next) {
        fail_next = false;
        return NULL;
    }
    return __real_kmalloc(size);
}

static const char *const names[] = {
    "hello.txt", "HELLO.txt", "1234567890123456789012345678901",
    "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m"
};
_Static_assert(sizeof(names) / sizeof(names[0]) == RAMFS_MAX_FILES, "Fill all slots");

static struct ramfs_file *saved[RAMFS_MAX_FILES];
static uint32_t initial_frames;
static unsigned passed;

static bool intact(const struct ramfs_dir *root, size_t count)
{
    if (root != ramfs_get_root() || root->parent || strncmp(root->name, "/", 2) ||
        root->file_count != count || root->dir_count != 0 ||
        ramfs_memory_used() != count * sizeof(struct ramfs_file) ||
        pmm_get_free_frames() != initial_frames) {
        return false;
    }
    for (size_t i = 0; i < RAMFS_MAX_DIRS; ++i) {
        if (root->dirs[i]) {
            return false;
        }
    }
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        const struct ramfs_file *file = root->files[i];
        if (i >= count) {
            if (file) {
                return false;
            }
        } else if (!file || file != saved[i] || file->data || file->size || file->capacity ||
                   strncmp(file->name, names[i], sizeof(file->name)) ||
                   ramfs_find_file(root, names[i]) != file) {
            return false;
        }
    }

    /* Each 44-byte request takes 48 payload bytes with heap alignment. */
    heap_stats_t stats;
    return heap_get_stats(&stats) && stats.used_bytes == count * 48u &&
           stats.block_count == count + 1 && stats.free_block_count == 1;
}

static bool create_next(struct ramfs_dir *root, size_t index)
{
    if (ramfs_create_file(root, names[index]) != RAMFS_OK) {
        return false;
    }
    saved[index] = root->files[index];
    return intact(root, index + 1);
}

static void pass(const char *name)
{
    printk("[RAMFS TEST] %u. %s: PASS\n", ++passed, name);
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        printk("[RAMFS TEST] FAIL group %u, line %u: %s\n", \
               passed + 1, (unsigned)__LINE__, #condition); \
        return; \
    } \
} while (0)

void ramfs_run_tests(void)
{
    printk("[RAMFS TEST] Starting\n");
    initial_frames = pmm_get_free_frames();
    CHECK(!ramfs_get_root() && !ramfs_memory_used());
    static struct ramfs_dir child = { .name = "home" };
    CHECK(ramfs_create_file(&child, "early") == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(!child.file_count && !ramfs_memory_used());
    CHECK(ramfs_init());
    pass("Initialization");

    struct ramfs_dir *root = ramfs_get_root();
    CHECK(root && intact(root, 0));
    pass("Root directory");

    CHECK(ramfs_name_valid(".config") && ramfs_name_valid("a-Z_9.txt"));
    CHECK(!ramfs_name_valid(NULL) && !ramfs_name_valid("") && !ramfs_name_valid("."));
    CHECK(!ramfs_name_valid("..") && !ramfs_name_valid("a/b") && !ramfs_name_valid("a b"));
    CHECK(!ramfs_name_valid("\x80") && !ramfs_name_valid("a\nb"));
    pass("Name validation");

    char long_name[RAMFS_NAME_MAX + 2];
    memset(long_name, 'x', sizeof(long_name));
    long_name[sizeof(long_name) - 1] = '\0';
    CHECK(strlen(names[2]) == RAMFS_NAME_MAX && ramfs_name_valid(names[2]));
    CHECK(!ramfs_name_valid(long_name));
    CHECK(ramfs_create_file(root, long_name) == RAMFS_ERR_INVALID_NAME);
    long_name[sizeof(long_name) - 1] = 'x';
    CHECK(!ramfs_name_valid(long_name + 1) && intact(root, 0));
    pass("Name boundaries");

    CHECK(!ramfs_find_file(root, names[0]) && !ramfs_find_dir(root, names[0]));
    CHECK(!ramfs_entry_exists(root, names[0]));
    pass("Empty lookup");

    CHECK(ramfs_create_file(root, names[0]) == RAMFS_OK);
    CHECK(root->file_count == 1 && root->files[0]);
    saved[0] = root->files[0];
    pass("File creation");

    CHECK(intact(root, 1) && ramfs_entry_exists(root, names[0]));
    CHECK(!ramfs_entry_exists(root, "hello") && !ramfs_entry_exists(root, "hello.txt1"));
    pass("File metadata");

    CHECK(ramfs_create_file(root, names[0]) == RAMFS_ERR_EXISTS);
    CHECK(intact(root, 1));
    pass("Duplicate names");

    CHECK(!ramfs_entry_exists(root, names[1]));
    CHECK(create_next(root, 1) && saved[0] != saved[1]);
    pass("Case sensitivity");

    /* Supply a child only for this check until directory creation exists. */
    child.parent = root;
    root->dirs[0] = &child;
    root->dir_count = 1;
    CHECK(ramfs_create_file(root, "home") == RAMFS_ERR_EXISTS);
    CHECK(root->dir_count == 1 && root->dirs[0] == &child && child.parent == root);
    CHECK(ramfs_find_dir(root, "home") == &child && !ramfs_find_file(root, "home"));
    root->dirs[0] = NULL;
    root->dir_count = 0;
    child.parent = NULL;
    CHECK(intact(root, 2));
    pass("Directory collision");

    CHECK(ramfs_create_file(NULL, "name") == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_create_file(root, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_create_file(root, "") == RAMFS_ERR_INVALID_NAME);
    CHECK(ramfs_create_file(root, "../a") == RAMFS_ERR_INVALID_NAME);
    CHECK(intact(root, 2));
    pass("Invalid arguments");

    size_t remaining = RAMFS_MEMORY_LIMIT - ramfs_memory_used();
    CHECK(!ramfs_test_alloc(0) && !ramfs_test_alloc(SIZE_MAX));
    void *buffer = ramfs_test_alloc(remaining);
    CHECK(buffer && ramfs_memory_used() == RAMFS_MEMORY_LIMIT);
    unsigned calls = allocation_calls;
    CHECK(ramfs_create_file(root, names[2]) == RAMFS_ERR_NO_MEMORY);
    CHECK(allocation_calls == calls && ramfs_memory_used() == RAMFS_MEMORY_LIMIT);
    ramfs_test_free(buffer, remaining);
    CHECK(intact(root, 2));
    pass("Memory accounting");

    fail_next = true;
    CHECK(ramfs_create_file(root, names[2]) == RAMFS_ERR_NO_MEMORY);
    CHECK(!fail_next && allocation_calls == calls + 1 && intact(root, 2));
    pass("Allocation failure");

    for (size_t i = 2; i < RAMFS_MAX_FILES; ++i) {
        CHECK(create_next(root, i));
    }
    CHECK(ramfs_create_file(root, "overflow") == RAMFS_ERR_DIR_FULL);
    CHECK(ramfs_create_file(root, names[0]) == RAMFS_ERR_EXISTS);
    pass("Directory capacity");

    CHECK(intact(root, RAMFS_MAX_FILES) && !ramfs_entry_exists(root, "overflow"));
    pass("Directory integrity");

    CHECK(!ramfs_init() && intact(root, RAMFS_MAX_FILES));
    pass("Reinitialization");

    printk("[RAMFS TEST] Files: %u/%u\n", root->file_count, RAMFS_MAX_FILES);
    printk("[RAMFS TEST] Memory used: %u bytes\n", ramfs_memory_used());
    printk("[RAMFS TEST] Frame leak: %u\n", initial_frames - pmm_get_free_frames());
    printk("[RAMFS TEST] Passed: %u/16\n", passed);
    printk("[RAMFS TEST] SUCCESS\n");
}
