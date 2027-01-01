# Choosing FAT16 for the test disk

**English** · [Русский](../ru/decisions/fat16.md)

[Step 17.2.1](../roadmap.md) selects FAT16 for the first disk file system. The [test image](../architecture.md#test-disk) remains unformatted. GRUB still boots from the ISO and the shell uses RAMFS.

## Why FAT16

A cluster groups consecutive sectors. The file allocation table (FAT) links the clusters of a file. With FAT16, entry N begins at byte offset 2 × N in a FAT copy. A two-byte entry fits entirely within one 512-byte sector. This makes the lookup easy to check using the existing [sector reader](../architecture.md#ata-read).

| Format | Data clusters | Implication for Houston |
|---|---:|---|
| FAT12 | < 4085 | Packed 12-bit entries share bytes and can cross sector boundaries. |
| FAT16 | 4085–65524 | Two-byte entries and a fixed root directory simplify initial lookup. The root has a fixed entry limit. |
| FAT32 | ≥ 65525 | The root uses a cluster chain. Even one sector per cluster cannot yield enough clusters on this image. |

## Does the image fit?

Use the number of complete data clusters, not the volume label or the file system type string. See the [Microsoft FAT specification 1.03, pp. 13–17](https://www.pcjs.org/documents/papers/microsoft/MS_FAT_OVERVIEW_103-2000-12-06.pdf#page=13).

One possible layout for 16 MiB uses 512-byte sectors, 4 sectors per cluster, 1 reserved sector including the boot sector, 2 FAT copies of 32 sectors each and 512 root entries of 32 bytes each.

```text
Root sectors    = 512 * 32 / 512 = 32
First data LBA  = 1 + 2 * 32 + 32 = 97
Data clusters   = floor((32768 - 97) / 4) = 8167
Entries per FAT = 32 * 512 / 2 = 8192
Required slots  = 8167 + 2 = 8169
```

The first two FAT slots are reserved. Each copy has enough entries. These numbers demonstrate feasibility only. The driver must derive the layout from the BIOS Parameter Block (BPB) and check every range against the device capacity.

## Initial scope

Start with one volume at LBA 0 without a partition table, 512-byte sectors and read-only access. First look up regular files by short ASCII 8.3 names in the root. Reject unsupported layouts, out-of-bounds references and cyclic cluster chains. Subdirectories, long names and writes are outside this first milestone. The choice of FAT16 does not change the RAMFS API or introduce a shell command.
