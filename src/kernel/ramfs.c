#include "kernel/ramfs.h"
#include "kernel/memory/heap.h"
#include "lib/string.h"

static struct ramfs_dir root;
static bool initialized;
static size_t memory_used;

size_t ramfs_memory_used(void)
{
    return memory_used;
}

/* The heap requires IRQs disabled and execution outside interrupt handlers. */
static void *ramfs_alloc(size_t size)
{
    if (size == 0 || memory_used > RAMFS_MEMORY_LIMIT ||
        size > RAMFS_MEMORY_LIMIT - memory_used) {
        return NULL;
    }

    void *ptr = kmalloc(size);
    if (ptr != NULL) {
        memory_used += size;
    }
    return ptr;
}

/* Keep this helper available to GDB until file operations need to free memory.
 * Pass the live allocation and its original request size, excluding padding. */
static __attribute__((used)) void ramfs_free(void *ptr, size_t size)
{
    if (ptr == NULL || size == 0 || size > memory_used) {
        return;
    }

    kfree(ptr);
    memory_used -= size;
}

#ifdef RAMFS_TESTS
void *ramfs_test_alloc(size_t size)
{
    return ramfs_alloc(size);
}

void ramfs_test_free(void *ptr, size_t size)
{
    ramfs_free(ptr, size);
}
#endif

bool ramfs_init(void)
{
    if (initialized) {
        return false;
    }

    /* Static initialization already cleared the name tail, pointers and counts. */
    root.name[0] = '/';
    initialized = true;
    return true;
}

struct ramfs_dir *ramfs_get_root(void)
{
    return initialized ? &root : NULL;
}

bool ramfs_name_valid(const char *name)
{
    if (name == NULL) {
        return false;
    }

    for (size_t i = 0; i <= RAMFS_NAME_MAX; ++i) {
        unsigned char c = name[i];
        if (c == '\0') {
            if (i == 0 || (i == 1 && name[0] == '.') ||
                (i == 2 && name[0] == '.' && name[1] == '.')) {
                return false;
            }
            return true;
        }
        if (!(('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') ||
              ('0' <= c && c <= '9') || c == '_' || c == '-' || c == '.')) {
            return false;
        }
    }
    return false;
}

struct ramfs_file *ramfs_find_file(const struct ramfs_dir *dir, const char *name)
{
    if (dir == NULL || !ramfs_name_valid(name)) {
        return NULL;
    }

    for (size_t i = 0; i < dir->file_count; ++i) {
        struct ramfs_file *file = dir->files[i];
        if (strncmp(file->name, name, sizeof(file->name)) == 0) {
            return file;
        }
    }
    return NULL;
}

struct ramfs_dir *ramfs_find_dir(const struct ramfs_dir *dir, const char *name)
{
    if (dir == NULL || !ramfs_name_valid(name)) {
        return NULL;
    }

    for (size_t i = 0; i < dir->dir_count; ++i) {
        struct ramfs_dir *child = dir->dirs[i];
        if (strncmp(child->name, name, sizeof(child->name)) == 0) {
            return child;
        }
    }
    return NULL;
}

bool ramfs_entry_exists(const struct ramfs_dir *dir, const char *name)
{
    return ramfs_find_file(dir, name) != NULL || ramfs_find_dir(dir, name) != NULL;
}

enum ramfs_result ramfs_create_file(struct ramfs_dir *dir, const char *name)
{
    if (!initialized || dir == NULL || name == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (!ramfs_name_valid(name)) {
        return RAMFS_ERR_INVALID_NAME;
    }
    if (ramfs_entry_exists(dir, name)) {
        return RAMFS_ERR_EXISTS;
    }
    if (dir->file_count >= RAMFS_MAX_FILES) {
        return RAMFS_ERR_DIR_FULL;
    }

    struct ramfs_file *file = ramfs_alloc(sizeof(*file));
    if (file == NULL) {
        return RAMFS_ERR_NO_MEMORY;
    }

    /* Validation guarantees a terminator within the name array. */
    *file = (struct ramfs_file){0};
    memcpy(file->name, name, strlen(name) + 1);
    dir->files[dir->file_count] = file;
    ++dir->file_count;
    return RAMFS_OK;
}
