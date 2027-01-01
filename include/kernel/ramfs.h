#ifndef HOUSTON_RAMFS_H
#define HOUSTON_RAMFS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Names and paths exclude the terminating NUL. Only the root is named "/".
 * Other names use ASCII letters, digits, '_', '-' and '.', except "." and "..". */
#define RAMFS_NAME_MAX      31u
#define RAMFS_MAX_FILES     16u /* Per directory. */
#define RAMFS_MAX_DIRS       8u /* Per directory. */
#define RAMFS_FILE_MAX_SIZE 4096u
#define RAMFS_INITIAL_CAPACITY 16u /* First buffer, doubled as needed. */
#define RAMFS_MAX_DEPTH      8u /* Root depth is zero. */

/* One slash per component, including the final file name. */
#define RAMFS_PATH_MAX ((RAMFS_MAX_DEPTH + 1u) * (RAMFS_NAME_MAX + 1u))

/* Total live heap requests for RAMFS, including metadata and buffer capacity. */
#define RAMFS_MEMORY_LIMIT (32u * 1024u)

enum ramfs_result {
    RAMFS_OK = 0,
    RAMFS_ERR_INVALID_ARGUMENT,
    RAMFS_ERR_INVALID_NAME,
    RAMFS_ERR_EXISTS,
    RAMFS_ERR_DIR_FULL,
    RAMFS_ERR_NO_MEMORY,
    RAMFS_ERR_FILE_TOO_LARGE,
    RAMFS_ERR_NOT_FOUND,
    RAMFS_ERR_IS_DIRECTORY,
    RAMFS_ERR_DEPTH_LIMIT
};

/* A new empty file needs only a name. The file owns its data buffer.
 * size <= capacity. data is NULL exactly when capacity is zero. */
struct ramfs_file {
    char name[RAMFS_NAME_MAX + 1];
    uint8_t *data;   /* Binary contents, no terminator required. */
    size_t size;     /* Bytes of file contents. */
    size_t capacity; /* Allocated buffer size in bytes. */
};

/* The root is named "/" and has no parent. Each directory owns its direct
 * children. Names are unique across both arrays. Child links form a tree.
 * Each count is bounded by its array length. Active pointers occupy the
 * first count slots and the remaining slots are NULL. */
struct ramfs_dir {
    char name[RAMFS_NAME_MAX + 1];
    struct ramfs_dir *parent; /* Non-owning, NULL only for the root. */
    struct ramfs_file *files[RAMFS_MAX_FILES];
    struct ramfs_dir *dirs[RAMFS_MAX_DIRS];
    size_t file_count;
    size_t dir_count;
};

enum ramfs_entry_type {
    RAMFS_ENTRY_DIR,
    RAMFS_ENTRY_FILE
};

struct ramfs_entry {
    const char *name; /* Borrowed until the listed object is deleted. */
    enum ramfs_entry_type type;
    size_t size; /* File length in bytes, zero for directories. */
};

/* Initialize once at boot. Repeated calls return false without changing RAMFS. */
bool ramfs_init(void);

/* NULL before initialization. The static root must never be freed. */
struct ramfs_dir *ramfs_get_root(void);

/* Sum of live RAMFS heap requests in bytes, excluding the static root. */
size_t ramfs_memory_used(void);

/* Validate one component without requiring RAMFS initialization.
 * A non-NULL name must be readable through NUL or RAMFS_NAME_MAX + 1 bytes,
 * whichever comes first. */
bool ramfs_name_valid(const char *name);

/* Exact, case-sensitive lookup among immediate children. The directory owns
 * the returned objects. A NULL directory, invalid name or missing entry
 * yields NULL or false. Validate names separately before creating entries. */
struct ramfs_file *ramfs_find_file(const struct ramfs_dir *dir, const char *name);
struct ramfs_dir *ramfs_find_dir(const struct ramfs_dir *dir, const char *name);
bool ramfs_entry_exists(const struct ramfs_dir *dir, const char *name);

/* List direct children by zero-based index, directories before files, each
 * in array order. Keep dir stable and provide writable output outside RAMFS.
 * Uninitialized RAMFS or NULL arguments yield RAMFS_ERR_INVALID_ARGUMENT.
 * Out-of-range indices yield RAMFS_ERR_NOT_FOUND. Errors leave entry intact. */
enum ramfs_result ramfs_get_entry(const struct ramfs_dir *dir, size_t index,
                                  struct ramfs_entry *entry);

/* Create an empty file in a live directory after RAMFS initialization.
 * Call with IRQs disabled outside interrupt handlers. Errors leave dir intact. */
enum ramfs_result ramfs_create_file(struct ramfs_dir *dir, const char *name);

/* Create one empty subdirectory in a live parent after RAMFS initialization.
 * Pass a single name with IRQs disabled outside interrupt handlers.
 * A parent at RAMFS_MAX_DEPTH cannot have subdirectories.
 * Errors leave the tree and memory usage unchanged. */
enum ramfs_result ramfs_create_dir(struct ramfs_dir *parent, const char *name);

/* Delete one file by name in a live directory with IRQs disabled outside
 * interrupt handlers. Success invalidates all pointers to the file and its
 * data, preserving the order and addresses of the remaining files. */
enum ramfs_result ramfs_delete_file(struct ramfs_dir *dir, const char *name);

/* Read up to count bytes from a valid, stable file. EOF is success with zero
 * bytes. Provide writable, disjoint storage for the result and copied bytes,
 * separate from the file. Only a zero count permits a NULL buffer. */
enum ramfs_result ramfs_read_file(const struct ramfs_file *file, size_t offset,
                                 void *buffer, size_t count, size_t *bytes_read);

/* Write all count bytes or leave the file unchanged. Zero-fill gaps.
 * A zero count permits a NULL buffer and leaves the file unchanged at any offset.
 * On failure, report zero bytes when bytes_written is non-NULL.
 * Call with IRQs disabled outside interrupt handlers. Keep the source,
 * result counter and file storage disjoint. */
enum ramfs_result ramfs_write_file(struct ramfs_file *file, size_t offset,
                                  const void *buffer, size_t count, size_t *bytes_written);

#ifdef RAMFS_TESTS
/* Exercise the budget independently of the per-file size limit. */
void *ramfs_test_alloc(size_t size);
void ramfs_test_free(void *ptr, size_t size);
#endif

#endif /* HOUSTON_RAMFS_H */
