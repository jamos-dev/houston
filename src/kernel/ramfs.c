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

/* Pass the live allocation and its original request size, excluding padding. */
static void ramfs_free(void *ptr, size_t size)
{
    if (ptr == NULL || size == 0 || size > memory_used) {
        return;
    }

    kfree(ptr);
    memory_used -= size;
}

static enum ramfs_result ramfs_ensure_capacity(struct ramfs_file *file, size_t required)
{
    if (file == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (required > RAMFS_FILE_MAX_SIZE) {
        return RAMFS_ERR_FILE_TOO_LARGE;
    }
    if (required <= file->capacity) {
        return RAMFS_OK;
    }

    size_t capacity = file->capacity ? file->capacity : RAMFS_INITIAL_CAPACITY;
    while (capacity < required) {
        if (capacity > RAMFS_FILE_MAX_SIZE / 2) {
            capacity = RAMFS_FILE_MAX_SIZE;
            break;
        }
        capacity *= 2;
    }

    uint8_t *data = ramfs_alloc(capacity);
    if (data == NULL) {
        return RAMFS_ERR_NO_MEMORY;
    }
    if (file->size != 0) {
        memcpy(data, file->data, file->size);
    }

    uint8_t *old_data = file->data;
    size_t old_capacity = file->capacity;
    file->data = data;
    file->capacity = capacity;
    ramfs_free(old_data, old_capacity);
    return RAMFS_OK;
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

/* Callers validate dir and name. SIZE_MAX means no matching file. */
static size_t ramfs_find_file_index(const struct ramfs_dir *dir, const char *name)
{
    for (size_t i = 0; i < dir->file_count; ++i) {
        const struct ramfs_file *file = dir->files[i];
        if (strncmp(file->name, name, sizeof(file->name)) == 0) {
            return i;
        }
    }
    return SIZE_MAX;
}

struct ramfs_file *ramfs_find_file(const struct ramfs_dir *dir, const char *name)
{
    if (dir == NULL || !ramfs_name_valid(name)) {
        return NULL;
    }

    size_t index = ramfs_find_file_index(dir, name);
    return index == SIZE_MAX ? NULL : dir->files[index];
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

enum ramfs_result ramfs_get_entry(const struct ramfs_dir *dir, size_t index,
                                  struct ramfs_entry *entry)
{
    if (!initialized || dir == NULL || entry == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }

    if (index < dir->dir_count) {
        *entry = (struct ramfs_entry){
            .name = dir->dirs[index]->name,
            .type = RAMFS_ENTRY_DIR,
            .size = 0
        };
        return RAMFS_OK;
    }

    index -= dir->dir_count;
    if (index >= dir->file_count) {
        return RAMFS_ERR_NOT_FOUND;
    }

    const struct ramfs_file *file = dir->files[index];
    *entry = (struct ramfs_entry){
        .name = file->name,
        .type = RAMFS_ENTRY_FILE,
        .size = file->size
    };
    return RAMFS_OK;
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

/* Stop at the limit: deeper parents cannot accept a child either. */
static size_t ramfs_dir_depth(const struct ramfs_dir *dir)
{
    size_t depth = 0;
    while (depth < RAMFS_MAX_DEPTH && dir->parent != NULL) {
        dir = dir->parent;
        ++depth;
    }
    return depth;
}

enum ramfs_result ramfs_create_dir(struct ramfs_dir *parent, const char *name)
{
    if (!initialized || parent == NULL || name == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (!ramfs_name_valid(name)) {
        return RAMFS_ERR_INVALID_NAME;
    }
    if (ramfs_entry_exists(parent, name)) {
        return RAMFS_ERR_EXISTS;
    }
    if (parent->dir_count >= RAMFS_MAX_DIRS) {
        return RAMFS_ERR_DIR_FULL;
    }
    if (ramfs_dir_depth(parent) >= RAMFS_MAX_DEPTH) {
        return RAMFS_ERR_DEPTH_LIMIT;
    }

    struct ramfs_dir *child = ramfs_alloc(sizeof(*child));
    if (child == NULL) {
        return RAMFS_ERR_NO_MEMORY;
    }

    *child = (struct ramfs_dir){ .parent = parent };
    memcpy(child->name, name, strlen(name) + 1);
    parent->dirs[parent->dir_count] = child;
    ++parent->dir_count;
    return RAMFS_OK;
}

enum ramfs_result ramfs_delete_file(struct ramfs_dir *dir, const char *name)
{
    if (!initialized || dir == NULL || name == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (!ramfs_name_valid(name)) {
        return RAMFS_ERR_INVALID_NAME;
    }

    size_t index = ramfs_find_file_index(dir, name);
    if (index == SIZE_MAX) {
        return ramfs_find_dir(dir, name) ? RAMFS_ERR_IS_DIRECTORY : RAMFS_ERR_NOT_FOUND;
    }

    struct ramfs_file *file = dir->files[index];
    for (size_t i = index; i + 1 < dir->file_count; ++i) {
        dir->files[i] = dir->files[i + 1];
    }
    --dir->file_count;
    dir->files[dir->file_count] = NULL;

    ramfs_free(file->data, file->capacity);
    ramfs_free(file, sizeof(*file));
    return RAMFS_OK;
}

enum ramfs_result ramfs_read_file(const struct ramfs_file *file, size_t offset,
                                 void *buffer, size_t count, size_t *bytes_read)
{
    if (bytes_read == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    *bytes_read = 0;
    if (file == NULL || (buffer == NULL && count != 0)) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (count == 0 || offset >= file->size) {
        return RAMFS_OK;
    }

    /* Subtract only after checking offset. The sum offset + count may wrap. */
    size_t available = file->size - offset;
    size_t length = count < available ? count : available;
    memcpy(buffer, file->data + offset, length);
    *bytes_read = length;
    return RAMFS_OK;
}

enum ramfs_result ramfs_write_file(struct ramfs_file *file, size_t offset,
                                  const void *buffer, size_t count, size_t *bytes_written)
{
    if (bytes_written == NULL) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    *bytes_written = 0;
    if (file == NULL || (buffer == NULL && count != 0)) {
        return RAMFS_ERR_INVALID_ARGUMENT;
    }
    if (count == 0) {
        return RAMFS_OK;
    }

    /* Check both bounds before adding offset and count. */
    if (offset > RAMFS_FILE_MAX_SIZE || count > RAMFS_FILE_MAX_SIZE - offset) {
        return RAMFS_ERR_FILE_TOO_LARGE;
    }
    size_t end = offset + count;
    enum ramfs_result result = ramfs_ensure_capacity(file, end);
    if (result != RAMFS_OK) {
        return result;
    }

    if (offset > file->size) {
        memset(file->data + file->size, 0, offset - file->size);
    }
    memcpy(file->data + offset, buffer, count);
    if (end > file->size) {
        file->size = end;
    }
    *bytes_written = count;
    return RAMFS_OK;
}
