#include "kernel/fs.h"
#include "kernel/ramfs.h"
#include "kernel/thread.h"
#include "lib/string.h"

_Static_assert(FS_NAME_MAX >= RAMFS_NAME_MAX, "FS entries must fit RAMFS names");

enum fs_result fs_validate_path(const char *path)
{
    if (path == NULL) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    if (path[0] != '/') {
        return FS_ERR_INVALID_PATH;
    }
    if (path[1] == '\0') {
        return FS_OK;
    }

    /* Terminate one component at a time for the RAMFS name validator. */
    char name[FS_NAME_MAX + 1];
    size_t length = 0;
    for (size_t i = 1; i <= FS_PATH_MAX; ++i) {
        char c = path[i];
        if (c == '/' || c == '\0') {
            name[length] = '\0';
            if (!ramfs_name_valid(name)) {
                return FS_ERR_INVALID_PATH;
            }
            if (c == '\0') {
                return FS_OK;
            }
            length = 0;
        } else {
            if (length == FS_NAME_MAX) {
                return FS_ERR_INVALID_PATH;
            }
            name[length++] = c;
        }
    }
    return FS_ERR_INVALID_PATH;
}

/* Exactly one pointer is non-NULL after successful lookup. */
struct fs_node {
    struct ramfs_dir *dir;
    struct ramfs_file *file;
};

/* Both resolvers require a stable path checked by fs_validate_path() and
 * IF clear until the caller finishes using the RAMFS pointers. The final
 * name borrows storage from path and need not exist in the parent. */
static enum fs_result fs_resolve_parent(const char *path, struct ramfs_dir **parent,
                                        const char **name)
{
    struct ramfs_dir *dir = ramfs_get_root();
    if (!dir || !path || !parent || !name) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    if (path[0] != '/' || path[1] == '\0') {
        return FS_ERR_INVALID_PATH; /* The root has no parent. */
    }

    const char *start = path + 1;
    char component[FS_NAME_MAX + 1];
    size_t length = 0;
    for (const char *p = start; *p != '\0'; ++p) {
        if (*p != '/') {
            if (length == FS_NAME_MAX) {
                return FS_ERR_INVALID_PATH;
            }
            component[length++] = *p;
            continue;
        }

        component[length] = '\0';
        struct ramfs_dir *child = ramfs_find_dir(dir, component);
        if (!child) {
            return ramfs_find_file(dir, component) ? FS_ERR_NOT_DIRECTORY : FS_ERR_NOT_FOUND;
        }
        dir = child;
        start = p + 1;
        length = 0;
    }

    *parent = dir;
    *name = start;
    return FS_OK;
}

/* The root is the only object without a final name in its parent. */
static enum fs_result fs_resolve(const char *path, struct fs_node *node)
{
    if (!path || !node) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    if (path[0] == '/' && path[1] == '\0') {
        struct ramfs_dir *root = ramfs_get_root();
        if (!root) {
            return FS_ERR_INVALID_ARGUMENT;
        }
        *node = (struct fs_node){ .dir = root };
        return FS_OK;
    }

    struct ramfs_dir *parent;
    const char *name;
    enum fs_result result = fs_resolve_parent(path, &parent, &name);
    if (result != FS_OK) {
        return result;
    }

    struct ramfs_dir *dir = ramfs_find_dir(parent, name);
    if (dir) {
        *node = (struct fs_node){ .dir = dir };
        return FS_OK;
    }
    struct ramfs_file *file = ramfs_find_file(parent, name);
    if (!file) {
        return FS_ERR_NOT_FOUND;
    }
    *node = (struct fs_node){ .file = file };
    return FS_OK;
}

static enum fs_result fs_from_ramfs(enum ramfs_result result)
{
    switch (result) {
    case RAMFS_OK:                   return FS_OK;
    case RAMFS_ERR_INVALID_ARGUMENT: return FS_ERR_INVALID_ARGUMENT;
    case RAMFS_ERR_INVALID_NAME:     return FS_ERR_INVALID_PATH;
    case RAMFS_ERR_EXISTS:           return FS_ERR_EXISTS;
    case RAMFS_ERR_DIR_FULL:         return FS_ERR_DIR_FULL;
    case RAMFS_ERR_NO_MEMORY:        return FS_ERR_NO_MEMORY;
    case RAMFS_ERR_FILE_TOO_LARGE:   return FS_ERR_FILE_TOO_LARGE;
    case RAMFS_ERR_NOT_FOUND:        return FS_ERR_NOT_FOUND;
    case RAMFS_ERR_IS_DIRECTORY:     return FS_ERR_IS_DIRECTORY;
    case RAMFS_ERR_DEPTH_LIMIT:      return FS_ERR_DEPTH_LIMIT;
    }
    return FS_ERR_INVALID_ARGUMENT;
}

static enum fs_result fs_create_node(const char *path, enum fs_entry_type type)
{
    enum fs_result result = fs_validate_path(path);
    if (result != FS_OK) {
        return result;
    }

    uint32_t flags = thread_irq_save();
    if (path[1] == '\0') {
        /* The root exists only after RAMFS initialization. */
        result = ramfs_get_root() ? FS_ERR_EXISTS : FS_ERR_INVALID_ARGUMENT;
    } else {
        struct ramfs_dir *parent;
        const char *name;
        result = fs_resolve_parent(path, &parent, &name);
        if (result == FS_OK) {
            enum ramfs_result created = type == FS_ENTRY_DIR
                ? ramfs_create_dir(parent, name)
                : ramfs_create_file(parent, name);
            result = fs_from_ramfs(created);
        }
    }
    thread_irq_restore(flags);
    return result;
}

enum fs_result fs_create(const char *path)
{
    return fs_create_node(path, FS_ENTRY_FILE);
}

enum fs_result fs_mkdir(const char *path)
{
    return fs_create_node(path, FS_ENTRY_DIR);
}

enum fs_result fs_remove(const char *path)
{
    enum fs_result result = fs_validate_path(path);
    if (result != FS_OK) {
        return result;
    }

    uint32_t flags = thread_irq_save();
    if (path[1] == '\0') {
        result = ramfs_get_root() ? FS_ERR_IS_DIRECTORY : FS_ERR_INVALID_ARGUMENT;
    } else {
        struct ramfs_dir *parent;
        const char *name;
        result = fs_resolve_parent(path, &parent, &name);
        if (result == FS_OK) {
            result = fs_from_ramfs(ramfs_delete_file(parent, name));
        }
    }
    thread_irq_restore(flags);
    return result;
}

static enum fs_result fs_validate_io(const char *path, const void *buffer,
                                     size_t count, size_t *bytes)
{
    if (!bytes) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    *bytes = 0;
    if (!buffer && count != 0) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    return fs_validate_path(path);
}

/* Keep IF clear from lookup through the last access to the file. */
static enum fs_result fs_resolve_file(const char *path, struct ramfs_file **file)
{
    struct fs_node node;
    enum fs_result result = fs_resolve(path, &node);
    if (result != FS_OK) {
        return result;
    }
    if (node.dir) {
        return FS_ERR_IS_DIRECTORY;
    }
    *file = node.file;
    return FS_OK;
}

enum fs_result fs_read(const char *path, size_t offset, void *buffer,
                       size_t count, size_t *bytes_read)
{
    enum fs_result result = fs_validate_io(path, buffer, count, bytes_read);
    if (result != FS_OK) {
        return result;
    }

    uint32_t flags = thread_irq_save();
    struct ramfs_file *file;
    result = fs_resolve_file(path, &file);
    if (result == FS_OK) {
        result = fs_from_ramfs(ramfs_read_file(file, offset, buffer, count, bytes_read));
    }
    thread_irq_restore(flags);
    return result;
}

enum fs_result fs_write(const char *path, size_t offset, const void *buffer,
                        size_t count, size_t *bytes_written)
{
    enum fs_result result = fs_validate_io(path, buffer, count, bytes_written);
    if (result != FS_OK) {
        return result;
    }

    uint32_t flags = thread_irq_save();
    struct ramfs_file *file;
    result = fs_resolve_file(path, &file);
    if (result == FS_OK) {
        result = fs_from_ramfs(ramfs_write_file(file, offset, buffer, count, bytes_written));
    }
    thread_irq_restore(flags);
    return result;
}

enum fs_result fs_get_entry(const char *path, size_t index, struct fs_entry *entry)
{
    if (!entry) {
        return FS_ERR_INVALID_ARGUMENT;
    }
    enum fs_result result = fs_validate_path(path);
    if (result != FS_OK) {
        return result;
    }

    uint32_t flags = thread_irq_save();
    struct fs_node node;
    result = fs_resolve(path, &node);
    if (result == FS_OK && !node.dir) {
        result = FS_ERR_NOT_DIRECTORY;
    }
    if (result == FS_OK) {
        struct ramfs_entry item;
        enum ramfs_result status = ramfs_get_entry(node.dir, index, &item);
        if (status == RAMFS_OK) {
            /* Copy the borrowed name while the object is still protected. */
            *entry = (struct fs_entry){
                .type = item.type == RAMFS_ENTRY_DIR ? FS_ENTRY_DIR : FS_ENTRY_FILE,
                .size = item.size
            };
            memcpy(entry->name, item.name, strlen(item.name) + 1);
        } else {
            /* Only a missing index in an existing directory means end. */
            result = status == RAMFS_ERR_NOT_FOUND ? FS_END : fs_from_ramfs(status);
        }
    }
    thread_irq_restore(flags);
    return result;
}
