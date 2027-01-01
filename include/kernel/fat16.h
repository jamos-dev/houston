#ifndef HOUSTON_KERNEL_FAT16_H
#define HOUSTON_KERNEL_FAT16_H

#include <stdint.h>

/* Decoded layout parameters, not a byte-for-byte disk structure. */
struct fat16_bpb {
    uint16_t bytes_per_sector;
    uint8_t sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t fat_count;
    uint16_t root_entries;
    uint16_t sectors_per_fat;
    uint32_t total_sectors;
};

/* Absolute sector offsets for a volume starting at LBA 0. */
struct fat16_layout {
    uint32_t fat_start;
    uint32_t root_start;
    uint32_t root_sectors;
    uint32_t data_start;
    uint32_t cluster_count;
};

enum fat16_result {
    FAT16_OK,
    FAT16_ERR_INVALID_ARGUMENT,
    FAT16_ERR_IO,
    FAT16_ERR_SIGNATURE,
    FAT16_ERR_BPB,
    FAT16_ERR_LAYOUT,
    FAT16_ERR_FAT12_RANGE,
    FAT16_ERR_FAT32_RANGE,
    FAT16_ERR_FAT_TOO_SMALL,
    FAT16_ERR_FAT_MISMATCH,
    FAT16_ERR_INVALID_LINK,
    FAT16_ERR_CHAIN_SHORT,
    FAT16_ERR_CHAIN_LONG,
    FAT16_ERR_INVALID_NAME,
    FAT16_ERR_NOT_FOUND,
    FAT16_ERR_BUFFER_TOO_SMALL,
    FAT16_ERR_READ_ONLY,
    FAT16_ERR_SIZE_MISMATCH,
    FAT16_ERR_NAME_EXISTS,
    FAT16_ERR_ROOT_FULL,
    FAT16_ERR_LFN,
    FAT16_ERR_NO_SPACE
};

enum fat16_entry_kind {
    FAT16_ENTRY_FREE,
    FAT16_ENTRY_RESERVED,
    FAT16_ENTRY_NEXT,
    FAT16_ENTRY_BAD,
    FAT16_ENTRY_EOC
};

struct fat16_entry {
    enum fat16_entry_kind kind;
    uint16_t value; /* Raw FAT word. Only NEXT is a cluster link. */
};

enum fat16_dir_kind {
    FAT16_DIR_END,
    FAT16_DIR_DELETED,
    FAT16_DIR_LFN,
    FAT16_DIR_VOLUME,
    FAT16_DIR_SUBDIR,
    FAT16_DIR_FILE,
    FAT16_DIR_UNSUPPORTED
};

struct fat16_dir_entry {
    enum fat16_dir_kind kind;
    uint8_t attributes;
    /* Only files and subdirectories have decoded metadata. */
    char name[13]; /* 8 + dot + 3 + NUL */
    uint16_t first_cluster;
    uint32_t size;
};

/* Read LBA 0 with PIT interrupts enabled. On failure leave *out unchanged.
 * Success validates individual fields only, not the FAT type or layout. */
enum fat16_result fat16_read_bpb(struct fat16_bpb *out);

/* Validate the geometry against the current ATA capacity without reading
 * sectors. Only FAT16_OK updates *out. */
enum fat16_result fat16_compute_layout(const struct fat16_bpb *bpb,
                                       struct fat16_layout *out);

/* Map a data cluster to its first sector without disk I/O. Invalid cluster
 * numbers return FAT16_ERR_INVALID_ARGUMENT. Errors leave *lba unchanged. */
enum fat16_result fat16_cluster_to_lba(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       uint32_t cluster, uint32_t *lba);

/* Read one data cluster's entry from every FAT copy with IRQ0 enabled.
 * Errors leave *out unchanged. Success classifies even non-chain entries. */
enum fat16_result fat16_read_entry(const struct fat16_bpb *bpb,
                                   const struct fat16_layout *layout,
                                   uint32_t cluster, struct fat16_entry *out);

/* Update one word in all copies with IRQ0 enabled and exclusive access.
 * Accept free, another data cluster or EOC. The caller owns chain integrity.
 * On I/O failure copies may differ. Stop writes and inspect the volume. */
enum fat16_result fat16_write_entry(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    uint32_t cluster, uint32_t value);

/* With IRQ0 enabled and a stable FAT, stop once enough free clusters
 * have been found for file_size bytes. No allocation or reservation. */
enum fat16_result fat16_check_free_space(const struct fat16_bpb *bpb,
                                         const struct fat16_layout *layout,
                                         uint32_t file_size);

/* Initialize a new chain from size bytes with IRQ0 enabled and exclusive
 * access. No directory update. Only success sets *first_cluster (0 if empty).
 * A late error can leave unreachable clusters or inconsistent FAT copies. */
enum fat16_result fat16_allocate_chain(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       const void *buffer, uint32_t size,
                                       uint32_t *first_cluster);

/* Check a regular file against a stable FAT with IRQ0 enabled. Empty files
 * require first_cluster == 0. A cycle also returns FAT16_ERR_CHAIN_LONG. */
enum fat16_result fat16_validate_chain(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       uint32_t first_cluster, uint32_t file_size);

/* Read one physical root slot with IRQ0 enabled. Start at index zero and
 * stop at FAT16_DIR_END or root_entries. Errors leave *out unchanged. */
enum fat16_result fat16_read_root_entry(const struct fat16_bpb *bpb,
                                        const struct fat16_layout *layout,
                                        uint32_t index, struct fat16_dir_entry *out);

/* Search regular files in the root by a single ASCII 8.3 name, with IRQ0
 * enabled. Only FAT16_OK updates *out. The chain is not validated here. */
enum fat16_result fat16_find_file(const struct fat16_bpb *bpb,
                                  const struct fat16_layout *layout,
                                  const char *name, struct fat16_dir_entry *out);

/* Find a free root index for a new ASCII 8.3 name with IRQ0 enabled.
 * No reservation or write. Errors leave *index unchanged. */
enum fat16_result fat16_find_free_root_slot(const struct fat16_bpb *bpb,
                                            const struct fat16_layout *layout,
                                            const char *name, uint32_t *index);

/* Create a new ASCII 8.3 root file with exclusive access and IRQ0 enabled.
 * A NULL buffer requires size zero. Inspect the volume after late errors:
 * the chain may be unreachable or the directory entry already visible. */
enum fat16_result fat16_create_file(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    const char *name, const void *buffer,
                                    uint32_t size);

/* Delete a writable ASCII 8.3 root file with IRQ0 enabled, exclusive
 * access and disjoint chains. Data remains on disk. No rollback on error. */
enum fat16_result fat16_delete_file(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    const char *name);

/* Read a whole root file with IRQ0 enabled and a stable FAT. No trailing NUL.
 * A NULL buffer requires zero capacity. Keep bytes_read separate from the
 * buffer and inputs. It reports the copied prefix even on a late I/O error. */
enum fat16_result fat16_read_file(const struct fat16_bpb *bpb,
                                  const struct fat16_layout *layout,
                                  const char *name, void *buffer,
                                  uint32_t capacity, uint32_t *bytes_read);

/* Overwrite a writable root file of exactly size bytes with IRQ0 enabled
 * and exclusive access to the volume. A NULL buffer requires size zero.
 * Keep bytes_written separate from all inputs. It counts flushed file bytes.
 * An I/O error may leave the next sector changed. No rollback or retry. */
enum fat16_result fat16_write_file(const struct fat16_bpb *bpb,
                                   const struct fat16_layout *layout,
                                   const char *name, const void *buffer,
                                   uint32_t size, uint32_t *bytes_written);

#endif
