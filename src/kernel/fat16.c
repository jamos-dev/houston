/* FAT16 volume starting at LBA 0. */
#include <stdbool.h>
#include "kernel/fat16.h"
#include "drivers/ata.h"
#include "lib/string.h"

#define FAT_DIR_ENTRY_BYTES 32u
#define FAT_ATTR_READ_ONLY 0x01u
#define FAT_ATTR_VOLUME 0x08u
#define FAT_ATTR_LFN 0x0Fu
#define FAT_ATTR_DIRECTORY 0x10u
#define FAT_ATTR_ARCHIVE 0x20u
#define FAT_DEFAULT_DATE 0x0021u /* 1980-01-01 until a clock is available. */
#define FAT_ATTR_RESERVED 0xC0u
#define FAT16_ENTRY_BYTES 2u
#define FAT16_MIN_CLUSTERS 4085u
#define FAT32_MIN_CLUSTERS 65525u
#define FAT16_FIRST_RESERVED 0xFFF0u /* Reserved, bad and end-of-chain markers. */
#define FAT16_BAD_CLUSTER 0xFFF7u
#define FAT16_FIRST_EOC 0xFFF8u

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_le32(const uint8_t *p)
{
    return read_le16(p) | ((uint32_t)read_le16(p + 2) << 16);
}

static void write_le16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static bool valid_bpb(const struct fat16_bpb *bpb)
{
    /* Houston supports clusters up to 32 KiB. */
    uint8_t spc = bpb->sectors_per_cluster;
    return bpb->bytes_per_sector == ATA_SECTOR_SIZE &&
           spc > 0 && spc <= 64 && (spc & (spc - 1)) == 0 &&
           bpb->reserved_sectors && bpb->fat_count && bpb->root_entries &&
           bpb->sectors_per_fat && bpb->total_sectors &&
           bpb->total_sectors <= ata_sector_count();
}

enum fat16_result fat16_read_bpb(struct fat16_bpb *out)
{
    if (!out)
        return FAT16_ERR_INVALID_ARGUMENT;

    uint8_t sector[ATA_SECTOR_SIZE];
    if (ata_read_sector(0, sector) != ATA_OK)
        return FAT16_ERR_IO;

    /* The boot signature is stored as bytes 55 AA at offsets 510 and 511. */
    if (read_le16(sector + 510) != 0xAA55)
        return FAT16_ERR_SIGNATURE;

    /* Exactly one BPB sector count must be populated. */
    uint16_t total16 = read_le16(sector + 19);
    uint32_t total32 = read_le32(sector + 32);
    if ((total16 == 0) == (total32 == 0))
        return FAT16_ERR_BPB;

    struct fat16_bpb bpb = {
        .bytes_per_sector = read_le16(sector + 11),
        .sectors_per_cluster = sector[13],
        .reserved_sectors = read_le16(sector + 14),
        .fat_count = sector[16],
        .root_entries = read_le16(sector + 17),
        .sectors_per_fat = read_le16(sector + 22),
        .total_sectors = total16 ? total16 : total32
    };

    /* The volume starts at LBA 0, so BPB_HiddSec must be zero. */
    if (read_le32(sector + 28) != 0 || !valid_bpb(&bpb))
        return FAT16_ERR_BPB;

    *out = bpb;
    return FAT16_OK;
}

enum fat16_result fat16_compute_layout(const struct fat16_bpb *bpb,
                                       struct fat16_layout *out)
{
    if (!bpb || !out)
        return FAT16_ERR_INVALID_ARGUMENT;
    if (!valid_bpb(bpb))
        return FAT16_ERR_BPB;

    /* With 16-bit entry counts and an 8-bit FAT count these products
     * fit in uint32_t. Round the fixed root up to whole sectors. */
    uint32_t root_bytes = (uint32_t)bpb->root_entries * FAT_DIR_ENTRY_BYTES;
    uint32_t root_sectors = (root_bytes + ATA_SECTOR_SIZE - 1) / ATA_SECTOR_SIZE;
    uint32_t fat_sectors = (uint32_t)bpb->fat_count * bpb->sectors_per_fat;

    /* Check remaining space before each addition. Leave room for data. */
    uint32_t fat_start = bpb->reserved_sectors;
    if (fat_start >= bpb->total_sectors ||
        fat_sectors >= bpb->total_sectors - fat_start)
        return FAT16_ERR_LAYOUT;

    uint32_t root_start = fat_start + fat_sectors;
    if (root_sectors >= bpb->total_sectors - root_start)
        return FAT16_ERR_LAYOUT;

    uint32_t data_start = root_start + root_sectors;
    uint32_t clusters = (bpb->total_sectors - data_start) / bpb->sectors_per_cluster;
    if (!clusters)
        return FAT16_ERR_LAYOUT;
    if (clusters < FAT16_MIN_CLUSTERS)
        return FAT16_ERR_FAT12_RANGE;
    if (clusters >= FAT32_MIN_CLUSTERS)
        return FAT16_ERR_FAT32_RANGE;

    /* Each copy needs slots for the data clusters plus FAT[0] and FAT[1]. */
    uint32_t entries = (uint32_t)bpb->sectors_per_fat * ATA_SECTOR_SIZE / FAT16_ENTRY_BYTES;
    if (entries < clusters + 2)
        return FAT16_ERR_FAT_TOO_SMALL;

    *out = (struct fat16_layout) {
        .fat_start = fat_start,
        .root_start = root_start,
        .root_sectors = root_sectors,
        .data_start = data_start,
        .cluster_count = clusters
    };
    return FAT16_OK;
}

static enum fat16_result validate_layout(const struct fat16_bpb *bpb,
                                         const struct fat16_layout *layout)
{
    if (!bpb || !layout)
        return FAT16_ERR_INVALID_ARGUMENT;

    struct fat16_layout expected;
    enum fat16_result result = fat16_compute_layout(bpb, &expected);
    if (result != FAT16_OK)
        return result;
    if (layout->fat_start != expected.fat_start ||
        layout->root_start != expected.root_start ||
        layout->root_sectors != expected.root_sectors ||
        layout->data_start != expected.data_start ||
        layout->cluster_count != expected.cluster_count)
        return FAT16_ERR_LAYOUT;

    return FAT16_OK;
}

static bool is_data_cluster(const struct fat16_layout *layout, uint32_t cluster)
{
    return cluster >= 2 && cluster < FAT16_FIRST_RESERVED &&
           cluster - 2 < layout->cluster_count;
}

static enum fat16_result validate_cluster(const struct fat16_bpb *bpb,
                                          const struct fat16_layout *layout,
                                          uint32_t cluster)
{
    enum fat16_result result = validate_layout(bpb, layout);
    if (result != FAT16_OK)
        return result;
    if (!is_data_cluster(layout, cluster))
        return FAT16_ERR_INVALID_ARGUMENT;
    return FAT16_OK;
}

enum fat16_result fat16_cluster_to_lba(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       uint32_t cluster, uint32_t *lba)
{
    if (!lba)
        return FAT16_ERR_INVALID_ARGUMENT;
    enum fat16_result result = validate_cluster(bpb, layout, cluster);
    if (result != FAT16_OK)
        return result;

    /* The validated count includes only whole clusters. */
    *lba = layout->data_start + (cluster - 2) * bpb->sectors_per_cluster;
    return FAT16_OK;
}

enum fat16_result fat16_read_entry(const struct fat16_bpb *bpb,
                                   const struct fat16_layout *layout,
                                   uint32_t cluster, struct fat16_entry *out)
{
    if (!out)
        return FAT16_ERR_INVALID_ARGUMENT;
    enum fat16_result result = validate_cluster(bpb, layout, cluster);
    if (result != FAT16_OK)
        return result;

    /* FAT[0] and FAT[1] occupy real slots. A word never straddles sectors. */
    uint32_t offset = cluster * FAT16_ENTRY_BYTES;
    uint32_t first = layout->fat_start + offset / ATA_SECTOR_SIZE;
    uint8_t sector[ATA_SECTOR_SIZE];
    uint16_t value = 0;
    for (uint32_t copy = 0; copy < bpb->fat_count; ++copy) {
        uint32_t lba = first + copy * bpb->sectors_per_fat;
        if (ata_read_sector(lba, sector) != ATA_OK)
            return FAT16_ERR_IO;
        uint16_t word = read_le16(sector + offset % ATA_SECTOR_SIZE);
        if (copy && word != value)
            return FAT16_ERR_FAT_MISMATCH;
        value = word;
    }

    enum fat16_entry_kind kind;
    if (value == 0)
        kind = FAT16_ENTRY_FREE;
    else if (value >= FAT16_FIRST_EOC)
        kind = FAT16_ENTRY_EOC;
    else if (value == FAT16_BAD_CLUSTER)
        kind = FAT16_ENTRY_BAD;
    else if (value == 1 || value >= FAT16_FIRST_RESERVED)
        kind = FAT16_ENTRY_RESERVED;
    else if (value - 2u >= layout->cluster_count)
        return FAT16_ERR_INVALID_LINK;
    else
        kind = FAT16_ENTRY_NEXT;

    out->kind = kind;
    out->value = value;
    return FAT16_OK;
}

enum fat16_result fat16_write_entry(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    uint32_t cluster, uint32_t value)
{
    /* Check every copy before the first write. Never reclaim bad or
     * reserved clusters, even if all copies agree on the marker. */
    struct fat16_entry old;
    enum fat16_result result = fat16_read_entry(bpb, layout, cluster, &old);
    if (result != FAT16_OK)
        return result;
    if (old.kind == FAT16_ENTRY_BAD || old.kind == FAT16_ENTRY_RESERVED)
        return FAT16_ERR_INVALID_LINK;

    bool eoc = value >= FAT16_FIRST_EOC && value <= UINT16_MAX;
    if (value != 0 && !eoc && (value == cluster || !is_data_cluster(layout, value)))
        return FAT16_ERR_INVALID_LINK;
    if (old.value == value)
        return FAT16_OK;

    uint32_t offset = cluster * FAT16_ENTRY_BYTES;
    uint32_t first = layout->fat_start + offset / ATA_SECTOR_SIZE;
    uint8_t sector[ATA_SECTOR_SIZE];
    for (uint32_t copy = 0; copy < bpb->fat_count; ++copy) {
        /* Preserve the neighboring words of this particular copy. */
        uint32_t lba = first + copy * bpb->sectors_per_fat;
        if (ata_read_sector(lba, sector) != ATA_OK)
            return FAT16_ERR_IO;
        uint8_t *word = sector + offset % ATA_SECTOR_SIZE;
        write_le16(word, (uint16_t)value);
        if (ata_write_sector(lba, sector) != ATA_OK)
            return FAT16_ERR_IO;
    }
    return FAT16_OK;
}

static uint32_t clusters_for_size(const struct fat16_bpb *bpb, uint32_t size)
{
    /* Round up without overflowing even for UINT32_MAX bytes. */
    uint32_t bytes = ATA_SECTOR_SIZE * bpb->sectors_per_cluster;
    return size ? 1 + (size - 1) / bytes : 0;
}

enum fat16_result fat16_check_free_space(const struct fat16_bpb *bpb,
                                         const struct fat16_layout *layout,
                                         uint32_t file_size)
{
    enum fat16_result result = validate_layout(bpb, layout);
    if (result != FAT16_OK)
        return result;

    uint32_t needed = clusters_for_size(bpb, file_size);
    if (!needed)
        return FAT16_OK;
    if (needed > layout->cluster_count)
        return FAT16_ERR_NO_SPACE;

    for (uint32_t cluster = 2; is_data_cluster(layout, cluster); ++cluster) {
        struct fat16_entry entry;
        result = fat16_read_entry(bpb, layout, cluster, &entry);
        if (result != FAT16_OK)
            return result;
        if (entry.kind != FAT16_ENTRY_FREE)
            continue;
        if (--needed == 0)
            return FAT16_OK;
    }
    return FAT16_ERR_NO_SPACE;
}

enum fat16_result fat16_allocate_chain(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       const void *buffer, uint32_t size,
                                       uint32_t *first_cluster)
{
    if (!first_cluster || (!buffer && size))
        return FAT16_ERR_INVALID_ARGUMENT;

    enum fat16_result result = fat16_check_free_space(bpb, layout, size);
    if (result != FAT16_OK)
        return result;
    if (!size) {
        *first_cluster = 0;
        return FAT16_OK;
    }

    const uint8_t *src = buffer;
    uint32_t first = 0;
    uint32_t previous = 0;
    uint32_t remaining = size;
    for (uint32_t cluster = 2; is_data_cluster(layout, cluster); ++cluster) {
        struct fat16_entry entry;
        result = fat16_read_entry(bpb, layout, cluster, &entry);
        if (result != FAT16_OK)
            return result;
        if (entry.kind != FAT16_ENTRY_FREE)
            continue;

        uint32_t lba;
        result = fat16_cluster_to_lba(bpb, layout, cluster, &lba);
        if (result != FAT16_OK)
            return result;

        /* Initialize the entire cluster, including unused sectors after EOF. */
        for (unsigned i = 0; i < bpb->sectors_per_cluster; ++i) {
            uint8_t sector[ATA_SECTOR_SIZE];
            uint32_t n = remaining < ATA_SECTOR_SIZE ? remaining : ATA_SECTOR_SIZE;
            memcpy(sector, src, n);
            memset(sector + n, 0, ATA_SECTOR_SIZE - n);
            if (ata_write_sector(lba + i, sector) != ATA_OK)
                return FAT16_ERR_IO;
            src += n;
            remaining -= n;
        }

        /* Terminate the new cluster before linking it into the chain. */
        result = fat16_write_entry(bpb, layout, cluster, UINT16_MAX);
        if (result != FAT16_OK)
            return result;
        if (previous) {
            result = fat16_write_entry(bpb, layout, previous, cluster);
            if (result != FAT16_OK)
                return result;
        } else {
            first = cluster;
        }
        if (!remaining) {
            *first_cluster = first;
            return FAT16_OK;
        }
        previous = cluster;
    }
    return FAT16_ERR_NO_SPACE;
}

enum fat16_result fat16_validate_chain(const struct fat16_bpb *bpb,
                                       const struct fat16_layout *layout,
                                       uint32_t first_cluster, uint32_t file_size)
{
    enum fat16_result result = validate_layout(bpb, layout);
    if (result != FAT16_OK)
        return result;
    if (file_size == 0)
        return first_cluster == 0 ? FAT16_OK : FAT16_ERR_INVALID_LINK;
    if (!is_data_cluster(layout, first_cluster))
        return FAT16_ERR_INVALID_LINK;

    uint32_t remaining = clusters_for_size(bpb, file_size);
    if (remaining > layout->cluster_count)
        return FAT16_ERR_CHAIN_SHORT;

    /* A cycle in a stable FAT cannot reach EOC. At the expected last
     * cluster any further link is an error, even if it points backwards. */
    uint32_t cluster = first_cluster;
    while (remaining > 0) {
        struct fat16_entry entry;
        result = fat16_read_entry(bpb, layout, cluster, &entry);
        if (result != FAT16_OK)
            return result;
        if (entry.kind == FAT16_ENTRY_EOC)
            return remaining == 1 ? FAT16_OK : FAT16_ERR_CHAIN_SHORT;
        if (entry.kind != FAT16_ENTRY_NEXT)
            return FAT16_ERR_INVALID_LINK;

        cluster = entry.value;
        --remaining;
    }
    return FAT16_ERR_CHAIN_LONG;
}

static bool valid_name_char(uint8_t ch)
{
    if (ch < 0x21 || ch > 0x7E)
        return false;
    for (const char *p = "\"*+,./:;<=>?[\\]|"; *p; ++p) {
        if (ch == *p)
            return false;
    }
    return true;
}

/* The base and extension are padded independently with trailing spaces. */
static bool decode_short_name(const uint8_t *raw, char name[13])
{
    unsigned length = 0;
    bool padding = false;
    for (unsigned i = 0; i < 11; ++i) {
        if (i == 8)
            padding = false;
        uint8_t ch = raw[i];
        if (ch == ' ') {
            padding = true;
            continue;
        }
        /* This also excludes the OEM first-byte escape 0x05. */
        if (padding || !valid_name_char(ch))
            return false;
        if (i == 8)
            name[length++] = '.';
        name[length++] = (char)ch;
    }
    name[length] = '\0';
    return length != 0 && raw[0] != ' ';
}

static struct fat16_dir_entry decode_root_entry(const uint8_t *raw)
{
    struct fat16_dir_entry entry = {0};
    uint8_t attr = raw[11]; /* DIR_Attr */
    entry.attributes = attr;
    if (raw[0] == 0x00)
        entry.kind = FAT16_DIR_END;
    else if (raw[0] == 0xE5)
        entry.kind = FAT16_DIR_DELETED;
    else if (attr == FAT_ATTR_LFN)
        entry.kind = FAT16_DIR_LFN;
    else if ((attr & FAT_ATTR_RESERVED) ||
             ((attr & FAT_ATTR_DIRECTORY) && (attr & FAT_ATTR_VOLUME)))
        entry.kind = FAT16_DIR_UNSUPPORTED;
    else if (attr & FAT_ATTR_VOLUME)
        entry.kind = FAT16_DIR_VOLUME;
    else if (read_le16(raw + 20) != 0 || !decode_short_name(raw, entry.name)) {
        /* DIR_FstClusHI must be zero on FAT16. */
        entry.kind = FAT16_DIR_UNSUPPORTED;
        entry.name[0] = '\0';
    } else {
        entry.kind = (attr & FAT_ATTR_DIRECTORY) ? FAT16_DIR_SUBDIR : FAT16_DIR_FILE;
        entry.first_cluster = read_le16(raw + 26); /* DIR_FstClusLO */
        entry.size = read_le32(raw + 28);          /* DIR_FileSize */
    }

    return entry;
}

enum fat16_result fat16_read_root_entry(const struct fat16_bpb *bpb,
                                        const struct fat16_layout *layout,
                                        uint32_t index, struct fat16_dir_entry *out)
{
    if (!out)
        return FAT16_ERR_INVALID_ARGUMENT;
    enum fat16_result result = validate_layout(bpb, layout);
    if (result != FAT16_OK)
        return result;
    if (index >= bpb->root_entries)
        return FAT16_ERR_INVALID_ARGUMENT;

    /* The 16-bit BPB entry count bounds the offset. Slots never straddle sectors. */
    uint32_t offset = index * FAT_DIR_ENTRY_BYTES;
    uint32_t lba = layout->root_start + offset / ATA_SECTOR_SIZE;
    uint8_t sector[ATA_SECTOR_SIZE];
    if (ata_read_sector(lba, sector) != ATA_OK)
        return FAT16_ERR_IO;

    const uint8_t *raw = sector + offset % ATA_SECTOR_SIZE;
    *out = decode_root_entry(raw);
    return FAT16_OK;
}

static uint8_t ascii_upper(uint8_t ch)
{
    return ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch;
}

/* Convert BASE.EXT to the two space-padded fields of DIR_Name. */
static bool encode_short_name(const char *name, uint8_t key[11])
{
    unsigned pos = 0;
    bool extension = false;
    for (unsigned i = 0; i < 11; ++i)
        key[i] = ' ';

    while (*name) {
        uint8_t ch = (uint8_t)*name++;
        if (ch == '.') {
            if (extension || pos == 0)
                return false;
            extension = true;
            pos = 8;
        } else {
            if (!valid_name_char(ch) || pos >= (extension ? 11u : 8u))
                return false;
            key[pos++] = ascii_upper(ch);
        }
    }
    return extension ? pos > 8 : pos > 0;
}

/* Lookup requests a file, creation a free index, deletion both the file
 * and its occupied index. Directory changes require a short-name root. */
static enum fat16_result scan_root(const struct fat16_bpb *bpb,
                                   const struct fat16_layout *layout,
                                   const char *name, struct fat16_dir_entry *file,
                                   uint32_t *index)
{
    if (!bpb || !layout || !name)
        return FAT16_ERR_INVALID_ARGUMENT;

    uint8_t key[11];
    if (!encode_short_name(name, key))
        return FAT16_ERR_INVALID_NAME;
    enum fat16_result result = validate_layout(bpb, layout);
    if (result != FAT16_OK)
        return result;

    bool found = false;
    uint32_t candidate = bpb->root_entries;
    /* Read each root sector once. Ignore padding in the last sector. */
    uint8_t sector[ATA_SECTOR_SIZE];
    const unsigned slots = ATA_SECTOR_SIZE / FAT_DIR_ENTRY_BYTES;
    for (uint32_t i = 0; i < bpb->root_entries; ++i) {
        if (i % slots == 0 &&
            ata_read_sector(layout->root_start + i / slots, sector) != ATA_OK)
            return FAT16_ERR_IO;

        const uint8_t *raw = sector + (i % slots) * FAT_DIR_ENTRY_BYTES;
        struct fat16_dir_entry entry = decode_root_entry(raw);
        if (entry.kind == FAT16_DIR_END || entry.kind == FAT16_DIR_DELETED) {
            if (candidate == bpb->root_entries)
                candidate = i;
            if (entry.kind == FAT16_DIR_END)
                break;
            /* A later live entry can still conflict with the new name. */
            continue;
        }
        if (index && entry.kind == FAT16_DIR_LFN)
            return FAT16_ERR_LFN;
        if (file && entry.kind != FAT16_DIR_FILE)
            continue;

        unsigned j = 0;
        while (j < sizeof(key) && ascii_upper(raw[j]) == key[j])
            ++j;
        if (j == sizeof(key)) {
            if (!file || found)
                return FAT16_ERR_NAME_EXISTS;
            *file = entry;
            if (!index)
                return FAT16_OK;
            /* Keep checking for live long names before deletion. */
            *index = i;
            found = true;
        }
    }
    if (file)
        return found ? FAT16_OK : FAT16_ERR_NOT_FOUND;
    if (candidate == bpb->root_entries)
        return FAT16_ERR_ROOT_FULL;
    *index = candidate;
    return FAT16_OK;
}

enum fat16_result fat16_find_file(const struct fat16_bpb *bpb,
                                  const struct fat16_layout *layout,
                                  const char *name, struct fat16_dir_entry *out)
{
    if (!out)
        return FAT16_ERR_INVALID_ARGUMENT;

    return scan_root(bpb, layout, name, out, 0);
}

enum fat16_result fat16_find_free_root_slot(const struct fat16_bpb *bpb,
                                            const struct fat16_layout *layout,
                                            const char *name, uint32_t *index)
{
    if (!index)
        return FAT16_ERR_INVALID_ARGUMENT;
    return scan_root(bpb, layout, name, 0, index);
}

enum fat16_result fat16_create_file(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    const char *name, const void *buffer,
                                    uint32_t size)
{
    if (!buffer && size)
        return FAT16_ERR_INVALID_ARGUMENT;

    uint32_t index;
    enum fat16_result result = fat16_find_free_root_slot(bpb, layout, name, &index);
    if (result != FAT16_OK)
        return result;

    uint32_t offset = index * FAT_DIR_ENTRY_BYTES;
    uint32_t lba = layout->root_start + offset / ATA_SECTOR_SIZE;
    uint8_t sector[ATA_SECTOR_SIZE];
    if (ata_read_sector(lba, sector) != ATA_OK)
        return FAT16_ERR_IO;

    uint8_t *raw = sector + offset % ATA_SECTOR_SIZE;
    bool move_end = raw[0] == 0 && index + 1 < bpb->root_entries;
    memset(raw, 0, FAT_DIR_ENTRY_BYTES);
    /* The slot search already validated the name. */
    encode_short_name(name, raw);
    raw[11] = FAT_ATTR_ARCHIVE;
    write_le16(raw + 16, FAT_DEFAULT_DATE);
    write_le16(raw + 18, FAT_DEFAULT_DATE);
    write_le16(raw + 24, FAT_DEFAULT_DATE);
    write_le16(raw + 28, (uint16_t)size);
    write_le16(raw + 30, (uint16_t)(size >> 16));

    uint32_t first;
    result = fat16_allocate_chain(bpb, layout, buffer, size, &first);
    if (result != FAT16_OK)
        return result;
    write_le16(raw + 26, (uint16_t)first);

    /* Keep stale entries hidden before publishing the new file. */
    if (move_end) {
        uint32_t next = (offset + FAT_DIR_ENTRY_BYTES) % ATA_SECTOR_SIZE;
        if (next) {
            sector[next] = 0;
        } else {
            uint8_t following[ATA_SECTOR_SIZE];
            if (ata_read_sector(lba + 1, following) != ATA_OK)
                return FAT16_ERR_IO;
            if (following[0]) {
                following[0] = 0;
                if (ata_write_sector(lba + 1, following) != ATA_OK)
                    return FAT16_ERR_IO;
            }
        }
    }
    return ata_write_sector(lba, sector) == ATA_OK ? FAT16_OK : FAT16_ERR_IO;
}

/* Re-read a validated link instead of storing the entire chain in memory. */
static enum fat16_result advance_cluster(const struct fat16_bpb *bpb,
                                         const struct fat16_layout *layout,
                                         uint32_t *cluster)
{
    struct fat16_entry entry;
    enum fat16_result result = fat16_read_entry(bpb, layout, *cluster, &entry);
    if (result != FAT16_OK)
        return result;
    if (entry.kind != FAT16_ENTRY_NEXT)
        return FAT16_ERR_INVALID_LINK;
    *cluster = entry.value;
    return FAT16_OK;
}

enum fat16_result fat16_delete_file(const struct fat16_bpb *bpb,
                                    const struct fat16_layout *layout,
                                    const char *name)
{
    struct fat16_dir_entry file;
    uint32_t index;
    enum fat16_result result = scan_root(bpb, layout, name, &file, &index);
    if (result != FAT16_OK)
        return result;
    if (file.attributes & FAT_ATTR_READ_ONLY)
        return FAT16_ERR_READ_ONLY;

    result = fat16_validate_chain(bpb, layout, file.first_cluster, file.size);
    if (result != FAT16_OK)
        return result;

    /* Hide the file and flush before making any cluster available again. */
    uint32_t offset = index * FAT_DIR_ENTRY_BYTES;
    uint32_t lba = layout->root_start + offset / ATA_SECTOR_SIZE;
    uint8_t sector[ATA_SECTOR_SIZE];
    if (ata_read_sector(lba, sector) != ATA_OK)
        return FAT16_ERR_IO;
    sector[offset % ATA_SECTOR_SIZE] = 0xE5;
    if (ata_write_sector(lba, sector) != ATA_OK)
        return FAT16_ERR_IO;

    uint32_t cluster = file.first_cluster;
    uint32_t remaining = clusters_for_size(bpb, file.size);
    while (remaining) {
        uint32_t current = cluster;
        /* Save the next link before clearing the current FAT word. */
        if (remaining > 1) {
            result = advance_cluster(bpb, layout, &cluster);
            if (result != FAT16_OK)
                return result;
        }
        result = fat16_write_entry(bpb, layout, current, 0);
        if (result != FAT16_OK)
            return result;
        --remaining;
    }
    return FAT16_OK;
}

enum fat16_result fat16_read_file(const struct fat16_bpb *bpb,
                                  const struct fat16_layout *layout,
                                  const char *name, void *buffer,
                                  uint32_t capacity, uint32_t *bytes_read)
{
    if (!bytes_read)
        return FAT16_ERR_INVALID_ARGUMENT;
    *bytes_read = 0;
    if (!buffer && capacity)
        return FAT16_ERR_INVALID_ARGUMENT;

    struct fat16_dir_entry file;
    enum fat16_result result = fat16_find_file(bpb, layout, name, &file);
    if (result != FAT16_OK)
        return result;
    if (file.size > capacity)
        return FAT16_ERR_BUFFER_TOO_SMALL;

    /* Reject a corrupt chain before exposing any file data. */
    result = fat16_validate_chain(bpb, layout, file.first_cluster, file.size);
    if (result != FAT16_OK)
        return result;

    uint8_t sector[ATA_SECTOR_SIZE];
    uint8_t *dst = buffer;
    uint32_t cluster = file.first_cluster;
    while (*bytes_read < file.size) {
        uint32_t lba;
        result = fat16_cluster_to_lba(bpb, layout, cluster, &lba);
        if (result != FAT16_OK)
            return result;

        for (unsigned i = 0; i < bpb->sectors_per_cluster; ++i) {
            if (ata_read_sector(lba + i, sector) != ATA_OK)
                return FAT16_ERR_IO;
            uint32_t count = file.size - *bytes_read;
            if (count > ATA_SECTOR_SIZE)
                count = ATA_SECTOR_SIZE;
            memcpy(dst + *bytes_read, sector, count);
            *bytes_read += count;
            if (*bytes_read == file.size)
                return FAT16_OK;
        }

        result = advance_cluster(bpb, layout, &cluster);
        if (result != FAT16_OK)
            return result;
    }
    return FAT16_OK;
}

enum fat16_result fat16_write_file(const struct fat16_bpb *bpb,
                                   const struct fat16_layout *layout,
                                   const char *name, const void *buffer,
                                   uint32_t size, uint32_t *bytes_written)
{
    if (!bytes_written)
        return FAT16_ERR_INVALID_ARGUMENT;
    *bytes_written = 0;
    if (!buffer && size)
        return FAT16_ERR_INVALID_ARGUMENT;

    struct fat16_dir_entry file;
    enum fat16_result result = fat16_find_file(bpb, layout, name, &file);
    if (result != FAT16_OK)
        return result;
    if (file.attributes & FAT_ATTR_READ_ONLY)
        return FAT16_ERR_READ_ONLY;
    if (size != file.size)
        return FAT16_ERR_SIZE_MISMATCH;

    result = fat16_validate_chain(bpb, layout, file.first_cluster, size);
    if (result != FAT16_OK)
        return result;

    const uint8_t *src = buffer;
    uint8_t sector[ATA_SECTOR_SIZE];
    uint32_t cluster = file.first_cluster;
    while (*bytes_written < size) {
        uint32_t lba;
        result = fat16_cluster_to_lba(bpb, layout, cluster, &lba);
        if (result != FAT16_OK)
            return result;

        for (unsigned i = 0; i < bpb->sectors_per_cluster; ++i) {
            const uint8_t *data = src + *bytes_written;
            uint32_t remaining = size - *bytes_written;
            if (remaining < ATA_SECTOR_SIZE) {
                /* Preserve the bytes beyond EOF in the final sector. */
                if (ata_read_sector(lba + i, sector) != ATA_OK)
                    return FAT16_ERR_IO;
                memcpy(sector, data, remaining);
                data = sector;
            }
            if (ata_write_sector(lba + i, data) != ATA_OK)
                return FAT16_ERR_IO;

            /* ATA_OK includes FLUSH CACHE. Count only file bytes. */
            if (remaining <= ATA_SECTOR_SIZE) {
                *bytes_written = size;
                return FAT16_OK;
            }
            *bytes_written += ATA_SECTOR_SIZE;
        }

        result = advance_cluster(bpb, layout, &cluster);
        if (result != FAT16_OK)
            return result;
    }
    return FAT16_OK;
}
