# FAT16 on disk

**English** · [Русский](../ru/specs/fat16.md)

[Step 17.2.2](../roadmap.md) follows the [FAT16 decision](../decisions/fat16.md). Houston will read a single volume starting at LBA 0 through the [ATA driver](../architecture.md#ata-read). The examples describe a possible volume. The current disk is blank. GRUB boots from the ISO.

Source — [Microsoft FAT specification 1.03](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf), pp. 9–18 and 22–26. The 512-byte sector, root-only search and ASCII names are Houston limits.

## Boot sector and BIOS Parameter Block (BPB)

Offsets are decimal bytes from the start of the sector. Decode unsigned little-endian fields byte by byte, including unaligned fields. Check bytes 510 and 511 for `55 AA` (word `0xAA55`). Neither this signature nor the type string proves that a volume is FAT16.

| Offset | Bytes | Field | Meaning |
|---:|---:|---|---|
| 0 | 3 | BS_jmpBoot | Jump to boot code |
| 3 | 8 | BS_OEMName | OEM identifier |
| 11 | 2 | BPB_BytsPerSec | Bytes per sector B |
| 13 | 1 | BPB_SecPerClus | Sectors per cluster S |
| 14 | 2 | BPB_RsvdSecCnt | Reserved sectors R including this sector |
| 16 | 1 | BPB_NumFATs | Number of FAT copies F |
| 17 | 2 | BPB_RootEntCnt | Root entry limit E |
| 19 | 2 | BPB_TotSec16 | Short sector count |
| 21 | 1 | BPB_Media | Media descriptor |
| 22 | 2 | BPB_FATSz16 | Sectors per FAT Z |
| 24 | 2 | BPB_SecPerTrk | Legacy sectors per track |
| 26 | 2 | BPB_NumHeads | Legacy head count |
| 28 | 4 | BPB_HiddSec | Sectors before volume, here 0 |
| 32 | 4 | BPB_TotSec32 | Sector count if TotSec16 is zero |
| 36 | 1 | BS_DrvNum | BIOS drive |
| 37 | 1 | BS_Reserved1 | Reserved |
| 38 | 1 | BS_BootSig | Extended signature 0x29 for the following three fields |
| 39 | 4 | BS_VolID | Serial number |
| 43 | 11 | BS_VolLab | Volume label |
| 54 | 8 | BS_FilSysType | Informational type string |
| 62 | 448 | — | Boot code and padding |
| 510 | 2 | — | Signature |

## Volume geometry

Require B = 512, S a power of two from 1 through 64 for this reader, and positive R, F, E and Z. Take T from the nonzero total field. Reject two nonzero totals, zero T or T above `ata_sector_count()`. Use checked arithmetic before subtracting or multiplying. Stop on any ATA result other than `ATA_OK`.

```text
rootSectors = (32 * E + B - 1) / B
fatStart    = R
rootStart   = R + F * Z
dataStart   = rootStart + rootSectors
N           = (T - dataStart) / S
clusterLBA  = dataStart + (c - 2) * S
```

All divisions round down. Require dataStart < T before calculating N. FAT16 requires 4085 ≤ N < 65525. Each FAT must have at least N + 2 entries. Check the entire cluster lies within the volume before reading it.

For T = 32768, S = 4, R = 1, F = 2, Z = 32 and E = 512, FAT copies span LBA 1–32 and 33–64. The root spans 65–96. There are 8167 complete clusters (2–8168) at 97–32764. The last three sectors 32765–32767 cannot form a cluster.

## FAT entries

FAT[0] holds the media byte with high bits set. FAT[1] is reserved for status flags. For cluster c, use sector `fatStart + (2*c)/B` and byte offset `(2*c)%B` in the first copy. Add Z sectors for the second copy. If corresponding links disagree, stop rather than guessing which chain to follow.

| Value | Meaning inside a chain |
|---|---|
| 0x0000 | Free, reject |
| 0x0001, 0xFFF0–0xFFF6 | Reserved, reject |
| 0x0002–0xFFEF | Next cluster, also require c ≤ N + 1 |
| 0xFFF7 | Bad cluster, reject |
| 0xFFF8–0xFFFF | End of chain (EOC) |

## Root directory and 8.3 names

Scan at most E entries of 32 bytes from rootStart. Entry i, starting at zero, lies at LBA `rootStart + i/16`, offset `(i%16)*32`. The FAT16 root has a fixed area outside the cluster chains.

| Offset | Bytes | Field | Meaning |
|---:|---:|---|---|
| 0 | 11 | DIR_Name | Base (8) and extension (3) |
| 11 | 1 | DIR_Attr | Attributes |
| 12 | 1 | DIR_NTRes | Reserved |
| 13 | 1 | DIR_CrtTimeTenth | Creation time fraction |
| 14 | 2 | DIR_CrtTime | Creation time |
| 16 | 2 | DIR_CrtDate | Creation date |
| 18 | 2 | DIR_LstAccDate | Last access date |
| 20 | 2 | DIR_FstClusHI | Zero for FAT16 |
| 22 | 2 | DIR_WrtTime | Last write time |
| 24 | 2 | DIR_WrtDate | Last write date |
| 26 | 2 | DIR_FstClusLO | First cluster |
| 28 | 4 | DIR_FileSize | Length in bytes |

Stop at first byte 0x00. Skip 0xE5 (deleted). Initial 0x05 encodes 0xE5 and falls outside ASCII. Skip long-name entries (attribute 0x0F), labels (bit 0x08) and directories (bit 0x10). A regular file need not have the archive bit set.

For lookup, uppercase the ASCII base and extension separately. Reject an empty base, multiple dots or overlong parts. Pad each part on the right with spaces. Compare exactly 11 bytes without a dot or NUL. For example, `hello.txt` becomes `HELLO   TXT`.

## Fragmented file

For an empty file expect first cluster 0 and read no data. Otherwise the expected chain length is `1 + (size - 1)/(B*S)`. Reject lengths above N. Validate each cluster before use. Require a valid next link until the final cluster, then require EOC. This strict policy rejects early termination, extra links and cycles in a stable FAT within a bounded number of steps. Copy only the remaining file bytes from the last cluster.

Example — `HELLO.TXT`, 5000 bytes, first cluster 2. Each cluster holds 2048 bytes. The final sector contributes only 392 bytes.

| Cluster | FAT value | LBA read | Bytes copied |
|---:|---:|---|---:|
| 2 | 7 | 97–100 | 2048 |
| 7 | 4 | 117–120 | 2048 |
| 4 | 0xFFFF | 105–106 | 904 |

<a id="fat16-overwrite"></a>

## 17.2.6.1. Same-size overwrite design

Step 17.2.6.2 implements [overwrite](../architecture.md#fat16-write-file) alongside [whole-file reads](../architecture.md#fat16-read-file).

```c
enum fat16_result fat16_write_file(
    const struct fat16_bpb *bpb,
    const struct fat16_layout *layout,
    const char *name,
    const void *buffer,
    uint32_t size,
    uint32_t *bytes_written);
```

Use a dedicated disposable image with a stable FAT, exclusive access and IRQ0 enabled. The caller supplies size readable bytes and a separate writable counter. The driver uses one 512-byte scratch sector for partial writes. No allocation, recursion, extension, truncation or metadata updates. Both FAT copies, directory entries (including timestamps and archive bits) and cluster allocation stay unchanged. Chain validation cannot detect clusters shared with other files. Only use fixtures known to have disjoint chains.

### Before the first write

1. Reject a NULL counter with `FAT16_ERR_INVALID_ARGUMENT`. Otherwise set it to zero before any other check. Require non-NULL BPB, layout and name. A NULL buffer is valid only for size 0.
2. Use [root lookup](../architecture.md#fat16-find) for a regular ASCII 8.3 file. Propagate lookup errors. Reject attribute bit `0x01` with `FAT16_ERR_READ_ONLY`, then reject a size different from the directory size with `FAT16_ERR_SIZE_MISMATCH`.
3. Run [full chain validation](../architecture.md#fat16-chain) and propagate its result on failure. For an empty writable file with first cluster 0 and size 0, return `FAT16_OK` without a data transfer. Any preflight failure leaves the disk unchanged.

### Transfer and failure semantics

Walk the validated chain again in file order using [cluster addresses](../architecture.md#fat16-cluster-lba) and [FAT links](../architecture.md#fat16-entry). Require NEXT while bytes remain after a cluster. Propagate link and address errors. At each sector compute `n = min(512, size - *bytes_written)`. For n = 512 pass the source slice directly. Otherwise read the existing sector, replace its first n bytes and preserve the suffix. Never access a sector beyond the file extent.

Use [ata_write_sector()](../architecture.md#ata-write) once per sector. Only `ATA_OK` confirms both transfer and flush. Then increment `*bytes_written` by n. Return `FAT16_OK` only when the counter equals size. Map ATA read, write and flush failures to `FAT16_ERR_IO`. Stop immediately without retry or rollback. The counter measures the confirmed prefix. Even with a zero counter a failed write or flush may have changed the affected sector. Overwrite is not atomic.

### Checks on disposable images

- Exercise sizes 0, 1, 511, 512, 513, 2047, 2048, 2049 and 5000. Compare the source, readback and entire image after restarting QEMU. Only the requested file bytes may change.
- Use the fragmented example above with a writable attribute. Write LBA 97–100, 117–120, 105 and 106 in order. Preserve the final 120 bytes of LBA 106 and all of LBA 107–108. The last successful sector adds 392 to 4608 confirmed bytes.
- Expect zero writes for invalid inputs, a missing or read-only file, either size mismatch, a cycle, an early EOC or conflicting FAT copies. With no flush support the ATA driver rejects the request before issuing WRITE.
- Inject failures on a second-pass FAT read, the final sector read, WRITE and FLUSH. Verify the counter and absence of further commands. A failed read of LBA 106 leaves 4608 confirmed bytes and the sector untouched. A failed flush there also reports 4608 but the sector state is unknown.

<a id="fat16-create-delete"></a>

## 17.2.7.1. Creating and deleting root files

The [root slot](../architecture.md#fat16-free-slot) and [space](../architecture.md#fat16-free-space) checks are implemented. [Single-entry writes](../architecture.md#fat16-write-entry) are available. [Chain allocation](../architecture.md#fat16-allocate-chain) is implemented. [Root file creation](../architecture.md#fat16-create-file) is implemented. [Root file deletion](../architecture.md#fat16-delete-file) is also implemented. Keep the [overwrite API](#fat16-overwrite) unchanged. Use the same exclusive disposable volume, disjoint chains and [ATA write and flush](../architecture.md#ata-write) rules. Require a consistent short-name root without live long-name entries. Reject such entries during the root scan to avoid orphaning a name or attaching it to a new file. No resizing, subdirectories, secure erase or shell changes.

### Create

1. Validate the ASCII 8.3 name and input bytes. Scan to 0x00 or the root limit. Reject collisions with any live short name, including directories and labels. Remember the first deleted slot (0xE5) or use the end marker. Report a full root separately from insufficient clusters.
2. Before writing, count enough free clusters (0x0000 in every FAT copy) in ascending order from 2 through N+1. Use the chain length formula above. Reject mismatches and shortages. An empty file needs no clusters and starts at 0.
3. Repeat the scan under exclusive access. Write each chosen cluster's data, zero its unused tail, mark it EOC (0xFFFF) in every copy, then link the preceding cluster to it in every copy. Keep only the first and previous cluster numbers between iterations. Preserve unrelated sector bytes with fresh read-modify-write operations.
4. When consuming 0x00, ensure the following slot starts with 0x00 if it exists. Prepare a different sector first or combine both changes in one sector. Publish the 32-byte entry last with the padded name, archive bit 0x20, low cluster word, size and zero high word. Use 1980-01-01 (0x0021) for dates and zero for times and reserved fields until a clock is available.

### Delete

Find the regular file, reject read-only files and validate the entire chain before writing. Mark the first name byte 0xE5 and flush. Only then walk the chain, saving the next link before clearing each entry in every copy. Empty files need only the directory change. Data sectors remain intact.

### Failures and verification

Stop on the first I/O error, including flush failure. No automatic retry or rollback. A failed operation may leave allocated clusters unreachable, copies inconsistent or the directory change already visible. Stop using the image for writes until checked. Ordering alone cannot prevent torn sectors.

On fresh QEMU images test 0, 1, 2048 and 2049 bytes with 2048-byte clusters, including fragmented free space. Restart after creation and deletion. Compare both FATs, root and data with expected images. Exercise a full root, insufficient clusters, deleted slots before duplicate names, end markers at sector boundaries and the last root slot. Expect no writes on preflight rejection. Inject failures at each write and flush, then inspect the image and verify no later writes.

<a id="fat16-shell"></a>

## 17.2.8.1. Shell command design

[`fat info`](../architecture.md#fat16-info), [`fat ls`](../architecture.md#fat16-ls), [`fat cat`](../architecture.md#fat16-cat), [`fat touch`](../architecture.md#fat16-touch), [`fat create`](../architecture.md#fat16-create), [`fat write`](../architecture.md#fat16-write) and [`fat rm`](../architecture.md#fat16-rm) are implemented. Keep existing RAMFS commands and absolute paths unchanged. Dispatch the exact lowercase word `fat` from the [Shell](../../src/kernel/shell/shell.c) to the [FAT16 API](../../include/kernel/fat16.h). Never fall back to RAMFS. Use one case-insensitive ASCII 8.3 root name without a path. Show usage for a missing or unknown subcommand or wrong argument count before disk access.

| Syntax | Behavior |
|---|---|
| `fat info` | Print total sectors, bytes per sector, sectors per cluster, FAT count, root entries, root and data LBAs and cluster count. Geometry only. |
| `fat ls` | Call fat16_read_root_entry() up to root_entries or FAT16_DIR_END. Print regular file names and byte sizes. Skip other entries. |
| `fat cat <name>` | Use fat16_read_file() with a 4096-byte static Shell buffer. Reject larger files without partial output. Display exactly bytes_read bytes as text, replacing nonprintable bytes except LF with a dot. Keep the prompt on a new line. |
| `fat touch <name>` | Create an empty file with fat16_create_file(). An existing name is an error. |
| `fat create <name> <text...>` | Create a new file from one or more words with fat16_create_file(). |
| `fat write <name> <text...>` | Call fat16_write_file() on an existing writable file of exactly the supplied byte length. |
| `fat rm <name>` | Call fat16_delete_file() on a writable regular file. Data sectors are not erased. |

The line limit is 127 printable ASCII bytes and 16 tokens including `fat`, leaving at most 13 text words. Join them with one space. Quotes are literal. Store neither NUL nor an implicit newline. Use create for initial text. A zero-byte file made by touch cannot grow with write.

### Disk access and errors

Run in Shell thread context with exclusive access and IRQ0 enabled for ATA timeouts. For each valid invocation check ata_sector_count() first. Zero means unavailable. Otherwise call fat16_read_bpb() and fat16_compute_layout() afresh. Never probe again, format or repair automatically. Report invalid signature, unsupported BPB, invalid layout or FAT type and undersized FAT separately from a missing disk. A valid layout does not verify every chain.

Use English diagnostics. Distinguish invalid names, missing files, collisions, read-only files, size mismatch, unsupported long names, buffer limit, full root and insufficient clusters. Identify FAT disagreement, invalid links, short or long chains and I/O failures. Treat invalid API arguments as internal errors. Stop on failure, report the confirmed byte count for a failed overwrite and never retry automatically. After an uncertain mutation, block further Shell writes until restart and inspect the image before reuse. A failed operation may already have changed metadata.

### Acceptance plan

Use only disposable QEMU images. Check missing, blank and valid disks, usage errors and unchanged RAMFS behavior. Verify that info, ls and cat leave the image identical. Check cat at 4096 and 4097 bytes. Run these commands on a valid image with both names unused.

```text
fat info
fat touch EMPTY.TXT
fat create TEST.TXT Hello
fat ls
fat cat TEST.TXT
fat write TEST.TXT World
fat write TEST.TXT Longer
```

The last command must fail without changing World. Restart QEMU on the same image and verify `fat cat TEST.TXT` displays World. Run `fat rm TEST.TXT` and verify the name disappears while EMPTY.TXT remains. Inject a late write error and verify that further mutations are blocked.
