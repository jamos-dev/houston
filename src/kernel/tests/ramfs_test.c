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

/* The last two bytes are spare capacity and must never reach the caller. */
static const uint8_t sample[] = {'A', 0, 'B', 0xFF, 'C', 0x11, 0x22};

static bool read_matches(const struct ramfs_file *file, size_t offset,
                         size_t count, size_t expected)
{
    uint8_t output[sizeof(sample) + 2];
    memset(output, 0xA5, sizeof(output));
    size_t actual = SIZE_MAX;
    if (ramfs_read_file(file, offset, output + 1, count, &actual) != RAMFS_OK ||
        actual != expected || output[0] != 0xA5) {
        return false;
    }
    for (size_t i = 0; i < sizeof(output) - 1; ++i) {
        uint8_t value = i < expected ? sample[offset + i] : 0xA5;
        if (output[i + 1] != value) {
            return false;
        }
    }
    return true;
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        printk("[RAMFS TEST] FAIL group %u, line %u: %s\n", \
               passed + 1, (unsigned)__LINE__, #condition); \
        return; \
    } \
} while (0)

/* Keep the maximum-size payload and readback off the boot stack. */
static uint8_t write_buffer[RAMFS_FILE_MAX_SIZE];
static uint8_t read_buffer[RAMFS_FILE_MAX_SIZE];

static bool contents_match(const struct ramfs_file *file, const void *expected, size_t size)
{
    size_t actual = SIZE_MAX;
    memset(read_buffer, 0xA5, sizeof(read_buffer));
    if (file->size != size || size > file->capacity ||
        ramfs_read_file(file, 0, read_buffer, sizeof(read_buffer), &actual) != RAMFS_OK ||
        actual != size) {
        return false;
    }
    const uint8_t *bytes = expected;
    for (size_t i = 0; i < size; ++i) {
        if (read_buffer[i] != bytes[i]) {
            return false;
        }
    }
    return true;
}

static bool write_all(struct ramfs_file *file, size_t offset, const void *data, size_t count)
{
    size_t written = SIZE_MAX;
    return ramfs_write_file(file, offset, data, count, &written) == RAMFS_OK &&
           written == count;
}

/* Failure cases target the first file, whose 16 bytes are all in use. */
static bool rejected(struct ramfs_file *file, size_t offset, const void *data,
                     size_t count, enum ramfs_result error)
{
    struct ramfs_file before = *file;
    uint8_t original[16];
    if (!before.data || before.size != sizeof(original) || before.capacity != sizeof(original)) {
        return false;
    }
    memcpy(original, before.data, sizeof(original));
    size_t usage = ramfs_memory_used();
    size_t written = SIZE_MAX;
    return ramfs_write_file(file, offset, data, count, &written) == error &&
           written == 0 && file->data == before.data && file->capacity == before.capacity &&
           !strncmp(file->name, before.name, sizeof(before.name)) &&
           ramfs_memory_used() == usage && contents_match(file, original, before.size);
}

static bool write_memory_ok(size_t second_capacity)
{
    size_t buffers = 16 + second_capacity;
    heap_stats_t stats;
    return ramfs_memory_used() == RAMFS_MAX_FILES * sizeof(struct ramfs_file) + buffers &&
           pmm_get_free_frames() == initial_frames && heap_get_stats(&stats) &&
           stats.used_bytes == RAMFS_MAX_FILES * 48u + buffers &&
           stats.block_count - stats.free_block_count == RAMFS_MAX_FILES + 2;
}

static void test_writes(struct ramfs_dir *root)
{
    struct ramfs_file *first = ramfs_find_file(root, names[0]);
    struct ramfs_file *second = ramfs_find_file(root, names[1]);
    CHECK(first && second && first != second);
    CHECK(write_all(first, 0, "Hello", 5));
    CHECK(first->capacity == 16 && contents_match(first, "Hello", 5));
    pass("First write");

    uint8_t *original = first->data;
    unsigned calls = allocation_calls;
    CHECK(write_all(first, 5, " World", 6));
    CHECK(contents_match(first, "Hello World", 11));
    pass("Append");

    CHECK(write_all(first, 1, "XY", 2));
    CHECK(contents_match(first, "HXYlo World", 11));
    pass("Overwrite");

    const uint8_t binary[] = {0, 0xFF};
    CHECK(write_all(first, 0, binary, sizeof(binary)));
    CHECK(contents_match(first, "\0\xFF" "Ylo World", 11));
    pass("Binary write");

    CHECK(write_all(first, SIZE_MAX, NULL, 0));
    CHECK(write_all(second, 10, NULL, 0));
    CHECK(!second->data && !second->size && !second->capacity);
    CHECK(contents_match(first, "\0\xFF" "Ylo World", 11));
    pass("Zero-length write");

    /* Dirty spare bytes so the gap cannot pass by chance. */
    memset(first->data + 11, 0xA5, 5);
    CHECK(write_all(first, 14, "AB", 2));
    const uint8_t expected[] = "\0\xFF" "Ylo World\0\0\0AB";
    CHECK(contents_match(first, expected, 16));
    pass("Gap filling");

    CHECK(first->data == original && first->capacity == 16 && allocation_calls == calls);
    pass("Capacity reuse");

    for (size_t i = 0; i < sizeof(write_buffer); ++i) {
        write_buffer[i] = (uint8_t)(i + 1);
    }
    /* Cross each boundary by one byte, then fill the remaining capacity. */
    for (size_t cap = 16; cap <= sizeof(write_buffer); cap *= 2) {
        size_t start = second->size;
        uintptr_t previous = (uintptr_t)second->data;
        calls = allocation_calls;
        CHECK(write_all(second, start, write_buffer + start, 1));
        CHECK(second->capacity == cap && (uintptr_t)second->data != previous);
        CHECK(contents_match(second, write_buffer, start + 1));
        CHECK(write_all(second, start + 1, write_buffer + start + 1, cap - start - 1));
        CHECK(contents_match(second, write_buffer, cap));
        CHECK(allocation_calls == calls + 1 && write_memory_ok(cap));
    }
    pass("Capacity growth");

    CHECK(contents_match(first, expected, 16) && first->data == original);
    CHECK(contents_match(second, write_buffer, sizeof(write_buffer)));
    pass("Data preservation");

    calls = allocation_calls;
    CHECK(write_all(second, 0, write_buffer, sizeof(write_buffer)));
    CHECK(write_all(second, sizeof(write_buffer) - 1, "Z", 1));
    write_buffer[sizeof(write_buffer) - 1] = 'Z';
    CHECK(contents_match(second, write_buffer, sizeof(write_buffer)));
    CHECK(allocation_calls == calls && second->capacity == RAMFS_FILE_MAX_SIZE);
    pass("Maximum file size");

    size_t written = SIZE_MAX;
    CHECK(ramfs_write_file(NULL, 0, "X", 1, &written) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(written == 0 && rejected(first, 0, NULL, 1, RAMFS_ERR_INVALID_ARGUMENT));
    CHECK(ramfs_write_file(first, 0, "X", 1, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(contents_match(first, expected, 16));
    pass("Invalid write arguments");

    CHECK(rejected(first, SIZE_MAX, "X", 1, RAMFS_ERR_FILE_TOO_LARGE));
    CHECK(rejected(first, 1, write_buffer, SIZE_MAX, RAMFS_ERR_FILE_TOO_LARGE));
    CHECK(rejected(first, RAMFS_FILE_MAX_SIZE, "X", 1, RAMFS_ERR_FILE_TOO_LARGE));
    CHECK(rejected(first, RAMFS_FILE_MAX_SIZE - 1, "XY", 2, RAMFS_ERR_FILE_TOO_LARGE));
    CHECK(allocation_calls == calls);
    pass("Overflow protection");

    /* Leave room for the 16-byte difference, but not the new 32-byte buffer. */
    size_t reserve = RAMFS_MEMORY_LIMIT - ramfs_memory_used() - 16;
    void *block = ramfs_test_alloc(reserve);
    CHECK(block);
    calls = allocation_calls;
    CHECK(rejected(first, 15, "XY", 2, RAMFS_ERR_NO_MEMORY));
    CHECK(allocation_calls == calls);
    ramfs_test_free(block, reserve);
    CHECK(write_memory_ok(sizeof(write_buffer)));
    pass("Memory budget failure");

    fail_next = true;
    CHECK(rejected(first, 15, "XY", 2, RAMFS_ERR_NO_MEMORY));
    CHECK(!fail_next && allocation_calls == calls + 1);
    pass("Heap allocation failure");

    CHECK(first->data == original && contents_match(first, expected, 16));
    CHECK(contents_match(second, write_buffer, sizeof(write_buffer)));
    CHECK(root->file_count == RAMFS_MAX_FILES && root->dir_count == 0);
    CHECK(root == ramfs_get_root() && !root->parent && !strncmp(root->name, "/", 2));
    for (size_t i = 0; i < RAMFS_MAX_DIRS; ++i) {
        CHECK(!root->dirs[i]);
    }
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        CHECK(root->files[i] == saved[i] && ramfs_find_file(root, names[i]) == saved[i]);
        if (i >= 2) {
            CHECK(!saved[i]->data && !saved[i]->size && !saved[i]->capacity);
        }
    }
    CHECK(write_memory_ok(sizeof(write_buffer)));
    pass("Write integrity");
}

static void test_deletions(struct ramfs_dir *root)
{
    /* The write tests leave two binary files followed by empty files. */
    unsigned calls = allocation_calls;
    CHECK(ramfs_delete_file(NULL, names[0]) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_delete_file(root, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_delete_file(root, "a/b") == RAMFS_ERR_INVALID_NAME);
    CHECK(ramfs_delete_file(root, "Hello.txt") == RAMFS_ERR_NOT_FOUND);
    CHECK(root->file_count == RAMFS_MAX_FILES && write_memory_ok(sizeof(write_buffer)));
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        CHECK(root->files[i] == saved[i]);
    }
    pass("Rejected deletions");

    size_t middle = RAMFS_MAX_FILES / 2;
    CHECK(ramfs_delete_file(root, names[middle]) == RAMFS_OK);
    CHECK(root->file_count == RAMFS_MAX_FILES - 1 && !root->files[root->file_count]);
    CHECK(!ramfs_entry_exists(root, names[middle]));
    for (size_t i = 0; i < root->file_count; ++i) {
        CHECK(root->files[i] == saved[i < middle ? i : i + 1]);
    }
    CHECK(contents_match(saved[1], write_buffer, sizeof(write_buffer)));
    CHECK(ramfs_memory_used() == root->file_count * sizeof(struct ramfs_file)
          + 16 + sizeof(write_buffer));
    pass("Delete middle entry");

    CHECK(ramfs_delete_file(root, names[middle]) == RAMFS_ERR_NOT_FOUND);
    CHECK(allocation_calls == calls);
    CHECK(ramfs_create_file(root, names[middle]) == RAMFS_OK);
    CHECK(root->file_count == RAMFS_MAX_FILES && write_memory_ok(sizeof(write_buffer)));
    struct ramfs_file *last = ramfs_find_file(root, names[middle]);
    CHECK(last && root->files[RAMFS_MAX_FILES - 1] == last);
    CHECK(!last->data && !last->size && !last->capacity);
    pass("Reuse name and directory slot");

    CHECK(ramfs_delete_file(root, names[middle]) == RAMFS_OK);
    CHECK(root->file_count == RAMFS_MAX_FILES - 1 && !root->files[root->file_count]);
    CHECK(root->files[root->file_count - 1] == saved[RAMFS_MAX_FILES - 1]);
    pass("Delete last entry");

    CHECK(ramfs_delete_file(root, names[0]) == RAMFS_OK);
    CHECK(!ramfs_entry_exists(root, names[0]));
    CHECK(root->file_count == RAMFS_MAX_FILES - 2 && !root->files[root->file_count]);
    CHECK(root->files[0] == saved[1] && ramfs_find_file(root, names[1]) == saved[1]);
    CHECK(contents_match(saved[1], write_buffer, sizeof(write_buffer)));
    CHECK(ramfs_memory_used() == root->file_count * sizeof(struct ramfs_file)
          + sizeof(write_buffer));
    pass("Delete first file with data");

    for (size_t i = 2; i < RAMFS_MAX_FILES; ++i) {
        if (i != middle) {
            CHECK(ramfs_delete_file(root, names[i]) == RAMFS_OK);
        }
    }
    CHECK(root->file_count == 1 && root->files[0] == saved[1]);
    CHECK(ramfs_delete_file(root, names[1]) == RAMFS_OK);
    CHECK(intact(root, 0));
    pass("Delete only file and reclaim heap");

    for (unsigned i = 0; i < 64; ++i) {
        CHECK(create_next(root, 0));
        CHECK(write_all(saved[0], 0, sample, sizeof(sample)));
        CHECK(saved[0]->capacity == RAMFS_INITIAL_CAPACITY);
        CHECK(ramfs_delete_file(root, names[0]) == RAMFS_OK);
        CHECK(intact(root, 0));
    }
    pass("Repeated deletion with spare capacity");
}

/* Each live test file owns one initial buffer. Heap payloads round up to 8 bytes. */
static bool tree_memory_ok(size_t dirs, size_t files)
{
    heap_stats_t stats;
    return ramfs_memory_used() == dirs * sizeof(struct ramfs_dir) +
           files * (sizeof(struct ramfs_file) + RAMFS_INITIAL_CAPACITY) &&
           pmm_get_free_frames() == initial_frames && heap_get_stats(&stats) &&
           stats.used_bytes == dirs * 144u + files * (48u + RAMFS_INITIAL_CAPACITY) &&
           stats.block_count - stats.free_block_count == dirs + 2 * files;
}

static struct ramfs_dir *add_child(struct ramfs_dir *parent, const char *name)
{
    size_t index = parent->dir_count;
    size_t before = ramfs_memory_used();
    if (ramfs_create_dir(parent, name) != RAMFS_OK) {
        return NULL;
    }
    struct ramfs_dir *child = ramfs_find_dir(parent, name);
    if (!child || child->parent != parent || child->dir_count || child->file_count ||
        parent->dir_count != index + 1 || parent->dirs[index] != child ||
        ramfs_memory_used() != before + sizeof(*child)) {
        return NULL;
    }
    for (size_t i = 0; i < RAMFS_MAX_DIRS; ++i) {
        if (child->dirs[i]) {
            return NULL;
        }
    }
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        if (child->files[i]) {
            return NULL;
        }
    }
    return child;
}

static void test_directories(struct ramfs_dir *root)
{
    unsigned calls = allocation_calls;
    CHECK(ramfs_create_dir(NULL, "home") == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_create_dir(root, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_create_dir(root, "..") == RAMFS_ERR_INVALID_NAME);
    CHECK(ramfs_create_dir(root, "a/b") == RAMFS_ERR_INVALID_NAME);
    CHECK(allocation_calls == calls && intact(root, 0));
    pass("Invalid directory arguments");

    struct ramfs_dir *home = add_child(root, "home");
    CHECK(home && tree_memory_ok(1, 0));
    CHECK(ramfs_create_dir(root, "home") == RAMFS_ERR_EXISTS);
    CHECK(ramfs_create_file(root, "home") == RAMFS_ERR_EXISTS);
    CHECK(root->dir_count == 1 && root->dirs[0] == home && tree_memory_ok(1, 0));
    pass("Empty directory and duplicate name");

    struct ramfs_dir *system = add_child(root, "system");
    struct ramfs_dir *docs = add_child(home, "documents");
    CHECK(system && docs);
    struct ramfs_dir *user_config = add_child(home, "config");
    struct ramfs_dir *sys_config = add_child(system, "config");
    CHECK(user_config && sys_config && user_config != sys_config);
    CHECK(tree_memory_ok(5, 0));
    pass("Independent names in sibling directories");

    CHECK(ramfs_create_file(docs, "notes.txt") == RAMFS_OK);
    struct ramfs_file *notes = ramfs_find_file(docs, "notes.txt");
    CHECK(notes && write_all(notes, 0, sample, sizeof(sample)));
    CHECK(ramfs_create_dir(docs, "notes.txt") == RAMFS_ERR_EXISTS);
    CHECK(!docs->dir_count && tree_memory_ok(5, 1));
    pass("Directory conflicts with file");

    size_t remaining = RAMFS_MEMORY_LIMIT - ramfs_memory_used();
    void *reserve = ramfs_test_alloc(remaining);
    CHECK(reserve && ramfs_memory_used() == RAMFS_MEMORY_LIMIT);
    calls = allocation_calls;
    CHECK(ramfs_create_dir(home, "new") == RAMFS_ERR_NO_MEMORY);
    CHECK(allocation_calls == calls && ramfs_memory_used() == RAMFS_MEMORY_LIMIT);
    ramfs_test_free(reserve, remaining);
    CHECK(home->dir_count == 2 && !home->dirs[2] && tree_memory_ok(5, 1));
    pass("Directory budget failure");

    fail_next = true;
    CHECK(ramfs_create_dir(home, "new") == RAMFS_ERR_NO_MEMORY);
    CHECK(!fail_next && allocation_calls == calls + 1);
    CHECK(home->dir_count == 2 && !home->dirs[2] && tree_memory_ok(5, 1));
    pass("Directory heap failure");

    struct ramfs_dir *top[RAMFS_MAX_DIRS] = {home, system};
    top[2] = add_child(root, "tmp");
    CHECK(top[2]);
    for (size_t i = 3; i < RAMFS_MAX_DIRS; ++i) {
        top[i] = add_child(root, names[i]);
        CHECK(top[i]);
    }
    CHECK(ramfs_create_dir(root, "overflow") == RAMFS_ERR_DIR_FULL);
    CHECK(ramfs_create_dir(root, "home") == RAMFS_ERR_EXISTS);
    CHECK(root->dir_count == RAMFS_MAX_DIRS && tree_memory_ok(11, 1));
    pass("Directory capacity and error priority");

    struct ramfs_dir *leaf = top[2];
    for (size_t depth = 1; depth < RAMFS_MAX_DEPTH; ++depth) {
        leaf = add_child(leaf, "sub");
        CHECK(leaf);
    }
    CHECK(ramfs_create_dir(leaf, "sub") == RAMFS_ERR_DEPTH_LIMIT);
    CHECK(!leaf->dir_count && !leaf->dirs[0] && tree_memory_ok(18, 1));
    pass("Directory depth limit");

    CHECK(ramfs_create_file(leaf, "deep") == RAMFS_OK);
    struct ramfs_file *deep = ramfs_find_file(leaf, "deep");
    CHECK(deep && write_all(deep, 0, "data", 4));
    CHECK(contents_match(deep, "data", 4) && tree_memory_ok(18, 2));
    pass("File at maximum depth");

    for (size_t i = 0; i < RAMFS_MAX_DIRS; ++i) {
        CHECK(root->dirs[i] == top[i] && top[i]->parent == root);
    }
    for (size_t depth = RAMFS_MAX_DEPTH; depth > 1; --depth) {
        CHECK(leaf->parent && leaf->parent->dir_count == 1);
        CHECK(ramfs_find_dir(leaf->parent, "sub") == leaf);
        leaf = leaf->parent;
    }
    CHECK(leaf == top[2] && !root->file_count && !root->parent);
    CHECK(ramfs_find_dir(home, "documents") == docs && docs->parent == home);
    CHECK(ramfs_find_dir(home, "config") == user_config && user_config->parent == home);
    CHECK(ramfs_find_dir(system, "config") == sys_config && sys_config->parent == system);
    CHECK(ramfs_find_file(docs, "notes.txt") == notes);
    CHECK(contents_match(notes, sample, sizeof(sample)) && tree_memory_ok(18, 2));
    pass("Directory tree integrity");
}

static bool listing_error(const struct ramfs_dir *dir, size_t index,
                          enum ramfs_result expected)
{
    const char *marker = "unchanged";
    struct ramfs_entry entry = {marker, RAMFS_ENTRY_FILE, SIZE_MAX};
    return ramfs_get_entry(dir, index, &entry) == expected &&
           entry.name == marker && entry.type == RAMFS_ENTRY_FILE && entry.size == SIZE_MAX;
}

/* Walk the two arrays separately to check the public index order. */
static bool listing_matches(const struct ramfs_dir *dir)
{
    size_t index = 0;
    struct ramfs_entry entry;
    for (size_t i = 0; i < dir->dir_count; ++i) {
        if (ramfs_get_entry(dir, index++, &entry) != RAMFS_OK ||
            entry.type != RAMFS_ENTRY_DIR || entry.name != dir->dirs[i]->name ||
            entry.size != 0) {
            return false;
        }
    }
    for (size_t i = 0; i < dir->file_count; ++i) {
        if (ramfs_get_entry(dir, index++, &entry) != RAMFS_OK ||
            entry.type != RAMFS_ENTRY_FILE || entry.name != dir->files[i]->name ||
            entry.size != dir->files[i]->size) {
            return false;
        }
    }
    return listing_error(dir, index, RAMFS_ERR_NOT_FOUND) &&
           listing_error(dir, SIZE_MAX, RAMFS_ERR_NOT_FOUND);
}

static void test_listing(struct ramfs_dir *root)
{
    /* The existing root already has directories named a through e. */
    static const char *const file_names[] = {
        "f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7",
        "f8", "f9", "f10", "f11", "f12", "f13", "f14", "f15"
    };
    _Static_assert(sizeof(file_names) / sizeof(file_names[0]) == RAMFS_MAX_FILES,
                   "Fill all file slots");
    struct ramfs_dir *home = ramfs_find_dir(root, "home");
    CHECK(home);
    struct ramfs_dir *empty = ramfs_find_dir(home, "config");
    struct ramfs_dir *docs = ramfs_find_dir(home, "documents");
    CHECK(empty && !empty->file_count && !empty->dir_count && listing_matches(empty));
    CHECK(listing_error(NULL, 0, RAMFS_ERR_INVALID_ARGUMENT));
    CHECK(ramfs_get_entry(root, 0, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    pass("Empty listing and invalid arguments");

    CHECK(docs && docs->file_count == 1 && !docs->dir_count && listing_matches(docs));
    CHECK(!root->file_count && root->dir_count == RAMFS_MAX_DIRS && listing_matches(root));
    pass("Files only and directories only");

    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        CHECK(ramfs_create_file(root, file_names[i]) == RAMFS_OK);
        saved[i] = root->files[i];
    }
    CHECK(write_all(saved[0], 0, sample, sizeof(sample)));
    CHECK(saved[0]->size < saved[0]->capacity);
    CHECK(root->file_count == RAMFS_MAX_FILES && listing_matches(root));
    pass("Full mixed listing and index boundaries");

    struct ramfs_dir snapshot = *root;
    heap_stats_t before, after;
    CHECK(heap_get_stats(&before));
    size_t usage = ramfs_memory_used();
    unsigned calls = allocation_calls;
    for (unsigned i = 0; i < 64; ++i) {
        CHECK(listing_matches(root));
    }
    CHECK(allocation_calls == calls && ramfs_memory_used() == usage);
    CHECK(pmm_get_free_frames() == initial_frames && heap_get_stats(&after));
    CHECK(before.total_bytes == after.total_bytes && before.used_bytes == after.used_bytes &&
          before.free_bytes == after.free_bytes && before.metadata_bytes == after.metadata_bytes &&
          before.block_count == after.block_count && before.free_block_count == after.free_block_count);
    CHECK(root->dir_count == snapshot.dir_count && root->file_count == snapshot.file_count);
    for (size_t i = 0; i < RAMFS_MAX_DIRS; ++i) {
        CHECK(root->dirs[i] == snapshot.dirs[i] && root->dirs[i]->parent == root);
    }
    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        CHECK(root->files[i] == saved[i] && ramfs_find_file(root, file_names[i]) == saved[i]);
    }
    CHECK(contents_match(saved[0], sample, sizeof(sample)));
    pass("Repeated listing without mutation or allocation");

    CHECK(ramfs_delete_file(root, file_names[1]) == RAMFS_OK);
    CHECK(root->file_count == RAMFS_MAX_FILES - 1 && listing_matches(root));
    for (size_t i = 1; i < root->file_count; ++i) {
        CHECK(root->files[i] == saved[i + 1]);
    }
    pass("Listing after deletion");

    CHECK(ramfs_create_file(root, file_names[1]) == RAMFS_OK);
    CHECK(root->file_count == RAMFS_MAX_FILES && listing_matches(root));
    CHECK(ramfs_find_file(root, file_names[1]) == root->files[RAMFS_MAX_FILES - 1]);
    pass("Recreated entry at end");

    for (size_t i = 0; i < RAMFS_MAX_FILES; ++i) {
        CHECK(ramfs_delete_file(root, file_names[i]) == RAMFS_OK);
    }
    CHECK(!root->file_count && listing_matches(root) && tree_memory_ok(18, 2));
    CHECK(contents_match(docs->files[0], sample, sizeof(sample)));
    pass("Listing cleanup and nested data");
}

void ramfs_run_tests(void)
{
    printk("[RAMFS TEST] Starting\n");
    initial_frames = pmm_get_free_frames();
    CHECK(!ramfs_get_root() && !ramfs_memory_used());
    static struct ramfs_dir child = { .name = "home" };
    CHECK(listing_error(&child, 0, RAMFS_ERR_INVALID_ARGUMENT));
    CHECK(ramfs_create_dir(&child, "early") == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(!child.dir_count && !child.dirs[0]);
    CHECK(ramfs_create_file(&child, "early") == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(ramfs_delete_file(&child, "early") == RAMFS_ERR_INVALID_ARGUMENT);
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
    CHECK(ramfs_delete_file(root, "home") == RAMFS_ERR_IS_DIRECTORY);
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

    calls = allocation_calls;
    uint8_t data[sizeof(sample)];
    memcpy(data, sample, sizeof(data));
    struct ramfs_file file = {
        .name = "sample.bin", .data = data, .size = 5, .capacity = sizeof(data)
    };
    size_t actual = SIZE_MAX;
    CHECK(read_matches(saved[0], 0, 1, 0));
    CHECK(read_matches(&file, 2, 0, 0));
    CHECK(ramfs_read_file(&file, 0, NULL, 0, &actual) == RAMFS_OK && actual == 0);
    pass("Empty and zero-length reads");

    CHECK(read_matches(&file, 0, 5, 5));
    CHECK(read_matches(&file, 1, 3, 3));
    CHECK(read_matches(&file, 4, 1, 1));
    pass("Binary and partial reads");

    CHECK(read_matches(&file, 3, SIZE_MAX, 2));
    CHECK(read_matches(&file, 5, 1, 0));
    CHECK(read_matches(&file, 6, 1, 0));
    CHECK(read_matches(&file, SIZE_MAX, SIZE_MAX, 0));
    pass("EOF and size limits");

    uint8_t byte = 0xA5;
    actual = SIZE_MAX;
    CHECK(ramfs_read_file(NULL, 0, &byte, 1, &actual) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(actual == 0 && byte == 0xA5);
    actual = SIZE_MAX;
    CHECK(ramfs_read_file(&file, 0, NULL, 1, &actual) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(actual == 0);
    CHECK(ramfs_read_file(&file, 0, &byte, 1, NULL) == RAMFS_ERR_INVALID_ARGUMENT);
    CHECK(byte == 0xA5);
    pass("Invalid read arguments");

    CHECK(file.data == data && file.size == 5 && file.capacity == sizeof(data));
    CHECK(strncmp(file.name, "sample.bin", sizeof(file.name)) == 0);
    for (size_t i = 0; i < sizeof(data); ++i) {
        CHECK(data[i] == sample[i]);
    }
    CHECK(allocation_calls == calls && intact(root, RAMFS_MAX_FILES));
    pass("Read integrity");

    test_writes(root);
    if (passed != 36) {
        return;
    }
    test_deletions(root);
    if (passed != 43) {
        return;
    }

    test_directories(root);
    if (passed != 53) {
        return;
    }
    test_listing(root);
    if (passed != 60) {
        return;
    }
    printk("[RAMFS TEST] Root directories: %u/%u\n", root->dir_count, RAMFS_MAX_DIRS);
    printk("[RAMFS TEST] Root files: %u/%u\n", root->file_count, RAMFS_MAX_FILES);
    printk("[RAMFS TEST] Memory used: %u bytes\n", ramfs_memory_used());
    printk("[RAMFS TEST] Frame leak: %u\n", initial_frames - pmm_get_free_frames());
    printk("[RAMFS TEST] Passed: %u/60\n", passed);
    printk("[RAMFS TEST] SUCCESS\n");
}
