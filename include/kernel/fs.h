#ifndef HOUSTON_FS_H
#define HOUSTON_FS_H

#include <stddef.h>

/* Byte limits exclude the terminating NUL. */
#define FS_NAME_MAX 31u
#define FS_PATH_MAX 288u

enum fs_result {
    FS_OK = 0,
    FS_END,
    FS_ERR_INVALID_ARGUMENT,
    FS_ERR_INVALID_PATH,
    FS_ERR_NOT_FOUND,
    FS_ERR_NOT_DIRECTORY,
    FS_ERR_IS_DIRECTORY,
    FS_ERR_EXISTS,
    FS_ERR_DIR_FULL,
    FS_ERR_DEPTH_LIMIT,
    FS_ERR_FILE_TOO_LARGE,
    FS_ERR_NO_MEMORY
};

enum fs_entry_type {
    FS_ENTRY_DIR,
    FS_ENTRY_FILE
};

/* Caller-owned snapshot, valid after IRQs are restored. */
struct fs_entry {
    char name[FS_NAME_MAX + 1];
    enum fs_entry_type type;
    size_t size; /* File length in bytes, zero for directories. */
};

/* Kernel thread context only. Each call preserves the incoming IF.
 * Use absolute, NUL-terminated paths without empty, "." or ".." components.
 * Pass stable, disjoint kernel storage for paths, buffers and outputs. */

/* Syntax only, independent of RAMFS initialization and directory depth.
 * A non-NULL path must be readable through NUL or FS_PATH_MAX + 1 bytes,
 * whichever comes first. */
enum fs_result fs_validate_path(const char *path);

/* Create an empty file or directory under an existing parent. */
enum fs_result fs_create(const char *path);
enum fs_result fs_mkdir(const char *path);

/* Delete a file only. */
enum fs_result fs_remove(const char *path);

/* Both byte counters are required and report zero on error when supplied.
 * A NULL buffer is allowed only for count == 0. Resolve the file even then.
 * Reads may be short. EOF is success with zero bytes. */
enum fs_result fs_read(const char *path, size_t offset, void *buffer,
                       size_t count, size_t *bytes_read);

/* Write all bytes or leave the file unchanged. Zero-fill gaps, keep the tail.
 * A zero-length write does not extend the file. */
enum fs_result fs_write(const char *path, size_t offset, const void *buffer,
                        size_t count, size_t *bytes_written);

/* List immediate children from index zero, directories first, then files.
 * Return FS_END for an out-of-range index, FS_ERR_NOT_FOUND for a missing path.
 * Only FS_OK changes entry. */
enum fs_result fs_get_entry(const char *path, size_t index, struct fs_entry *entry);

#endif /* HOUSTON_FS_H */
