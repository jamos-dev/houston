#!/usr/bin/env python3
"""Create Houston's fixed FAT16 test volume without formatting a device."""

from pathlib import Path
import struct
import sys

IMAGE = Path("build/fat16.img")
SECTOR = 512
SECTORS = 32768
CLUSTER = 4 * SECTOR
FAT_SECTORS = 32
ROOT_ENTRIES = 512
ROOT = (1 + 2 * FAT_SECTORS) * SECTOR
DATA = ROOT + ROOT_ENTRIES * 32
DATE = 0x0021  # 1980-01-01


def boot_sector():
    boot = bytearray(SECTOR)
    boot[:11] = b"\xeb\x3c\x90HOUSTON "
    # BPB: one reserved sector, two FATs, fixed disk, no partition offset.
    struct.pack_into("<HBHBHHBHHHII", boot, 11, SECTOR, CLUSTER // SECTOR,
                     1, 2, ROOT_ENTRIES, SECTORS, 0xF8, FAT_SECTORS, 63, 16, 0, 0)
    # Extended BPB with a fixed serial number for reproducible images.
    struct.pack_into("<BBBI11s8s", boot, 36, 0x80, 0, 0x29, 0x4853544E,
                     b"NO NAME    ", b"FAT16   ")
    boot[510:] = b"\x55\xaa"
    return boot


def create_image(boot):
    image = bytearray(SECTORS * SECTOR)
    image[:SECTOR] = boot
    fat = bytearray(FAT_SECTORS * SECTOR)
    struct.pack_into("<HH", fat, 0, 0xFFF8, 0xFFFF)

    # Explicit chains make the binary file cross a non-contiguous link.
    files = [
        (b"HELLO   TXT", b"Hello, Houston!", [2]),
        (b"README  TXT", b"Try fat info, fat ls and fat cat HELLO.TXT\n", [3]),
        (b"EMPTY   TXT", b"", []),
        (b"DATA    BIN", bytes(i % 251 for i in range(4096)), [4, 7]),
    ]
    for index, (name, data, chain) in enumerate(files):
        assert len(chain) == (len(data) + CLUSTER - 1) // CLUSTER
        struct.pack_into("<11sB4xHH4xHHI", image, ROOT + index * 32,
                         name, 0x20, DATE, DATE, DATE, chain[0] if chain else 0,
                         len(data))
        for i, cluster in enumerate(chain):
            link = chain[i + 1] if i + 1 < len(chain) else 0xFFFF
            struct.pack_into("<H", fat, cluster * 2, link)
            start = DATA + (cluster - 2) * CLUSTER
            chunk = data[i * CLUSTER:(i + 1) * CLUSTER]
            image[start:start + len(chunk)] = chunk

    image[SECTOR:ROOT] = fat * 2
    with IMAGE.open("xb") as output:
        output.write(image)


def main():
    if IMAGE.parent.is_symlink() or IMAGE.is_symlink():
        sys.exit("Refusing a symlinked FAT16 image path")
    IMAGE.parent.mkdir(exist_ok=True)
    boot = boot_sector()
    if IMAGE.exists():
        info = IMAGE.stat()
        if (not IMAGE.is_file() or info.st_nlink != 1
                or info.st_size != SECTORS * SECTOR):
            sys.exit("Expected a standalone 16 MiB regular FAT16 test image")
        with IMAGE.open("rb") as source:
            if source.read(SECTOR) != boot:
                sys.exit("Unexpected FAT16 test boot sector. Move the image aside first.")
        print(f"Keeping {IMAGE}")
        return
    create_image(boot)
    print(f"Created {IMAGE}")


if __name__ == "__main__":
    main()
