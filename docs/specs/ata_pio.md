# ATA PIO on the primary IDE channel

**English** · [Русский](../ru/specs/ata_pio.md)

[Step 17.1.2](../roadmap.md) describes the protocol for the [QEMU configuration](../architecture.md#ata-pio). The kernel implements [IDENTIFY](../architecture.md#ata-identify). [Single-sector reads](../architecture.md#ata-read) are available. [Writes](../architecture.md#ata-write) require FLUSH CACHE. Houston still uses RAMFS. Assume one caller, device 0, one 512-byte sector per request and LBA28. Leave the secondary CD-ROM channel alone.
Compare the [operation result](../architecture.md#ata-results) with `ATA_OK`. Zero means success.

## Registers

Use byte accesses except for Data. The same port can have different meanings on reads and writes.

| Port | Read | Write |
|---|---|---|
| 0x1F0 | Data (16 bits) | Data (16 bits) |
| 0x1F1 | Error | Features |
| 0x1F2 | Sector Count | Sector Count |
| 0x1F3 | LBA Low | LBA Low |
| 0x1F4 | LBA Mid | LBA Mid |
| 0x1F5 | LBA High | LBA High |
| 0x1F6 | Device | Device |
| 0x1F7 | Status | Command |
| 0x3F6 | Alternate Status | Device Control |

Poll Alternate Status. Reading Status acknowledges a pending device interrupt. Alternate Status preserves it. Set nIEN (bit 1 of Device Control, value `0x02`) for polling and leave SRST (bit 2) clear. Keep timer IRQ0 enabled. The [byte I/O helpers](../../include/arch/i386/io.h) cover control registers. For Data, [word I/O helpers](../architecture.md#word-io) implement `in ax, dx` and `out dx, ax`. C will sequence the operations. Two byte reads cannot substitute for one word transfer.

## Polling and failure

| Bit | Mask | Meaning |
|---|---|---|
| BSY | 0x80 | Busy. Ignore the remaining bits while set. |
| DRDY | 0x40 | Ready to accept a normal disk command. |
| DF | 0x20 | Device fault. |
| DRQ | 0x08 | The device requests a data block. |
| ERR | 0x01 | Command error. Inspect Error. |

1. Check for an unmapped bus (`0xFF`) before writing. Before selection, a zero status can belong to an absent slave. Select device 0 before treating zero as absence. A persistent `0x00` or `0xFF` on this target means no usable device. Require successful identification before disk I/O.
2. Before selection and before issuing a command, wait for BSY and DRQ to clear. After selection require DRDY for normal disk commands. An old ERR can describe the previous command. Never issue a new command over a pending data phase.
3. Allow at least 400 ns for status to settle after selection, command issue and the last word of a block. Repeated Alternate Status reads are a common emulation technique. A fixed read count alone gives no portable timing guarantee.
4. After issue, wait while BSY is set. Once clear, check DF and ERR before accepting data or success. For a data phase require DRQ. For completion require both BSY and DRQ clear. Sample Status at the end and check errors again. DRDY alone does not authorize a transfer.
5. Bound every wait. Compare unsigned elapsed PIT ticks with a phase budget using `(uint32_t)(now - start) >= budget` across wraparound. Also bound poll iterations if ticks stop. Allow 2 seconds per ordinary phase and 60 seconds for flush. FLUSH CACHE may exceed 30 seconds.

On failure record the command, phase, LBA if applicable and last status. With BSY clear and ERR set, capture Error before another command. Examples include ABRT (0x04, aborted), IDNF (0x10, address not found) and UNC (0x40, uncorrectable data). Discard failed reads. A timed-out write may have changed the disk. Stop using a stuck channel or an unfinished data phase until recovery. Do not retry writes automatically.

## Device discovery

Select device 0 with `0xA0`, clear Sector Count and all three LBA bytes, then issue IDENTIFY DEVICE (`0xEC`). Wait for data or failure. A failed probe with LBA Mid/High `0x14/0xEB` suggests ATAPI. Reject unsupported devices. Read 256 words from Data and check completion. Word indices start at zero.

- Require ATA device type (word 0 bit 15 clear) and LBA support (word 49 bit 9 set).
- Combine words 60 and 61 as `w[60] | ((uint32_t)w[61] << 16)`. Reject zero capacity. Require both `lba < capacity` and `lba < 0x10000000`.
- For this QEMU disk the logical sector is 512 bytes. If word 106 bits 15:14 are `01` and bit 12 is set, words 117–118 specify a longer logical sector in words. Reject it. Bit 13 alone concerns physical sector layout.

## One sector

Validate the address and a 512-byte buffer before issuing I/O. Select device 0 with `0xE0 | ((lba >> 24) & 0x0F)`. Set Features to 0 and Sector Count to 1 (0 encodes 256 sectors). Write bits 7:0, 15:8 and 23:16 to Low, Mid and High. Write Command last. For LBA `0x01234567` the bytes are `0x67 0x45 0x23` and Device is `0xE1`. This encoding example exceeds the test disk capacity.

- READ SECTORS (`0x20`). Wait for DRQ, read 256 words, then check completion before exposing the buffer. Each low byte precedes its high byte in memory.
- WRITE SECTORS (`0x30`). Poll for the first DRQ, send 256 words, then wait for completion. Transferring the last word does not establish success.
- FLUSH CACHE (`0xE7`). Check support first (word 83 bits 15:14 equal `01`, bit 12 set) before accepting a write requiring flush. After a successful write issue this separate command without a data phase and wait for completion. Report any flush failure. Use only a disposable image for future write tests.

## Monitor check

Use the linked QEMU setup with `-S` to hold the guest CPU stopped. In the monitor use `o /b` for byte writes, `i /b` for status and `i /h 0x1f0` for each of the 256 words. QEMU monitor format `/w` reads 32 bits.

QEMU 11.2.0 with a 16 MiB null-co device returned status `0x50 → 0x58 → 0x50` before IDENTIFY, at DRQ and after transfer. Words 0, 49, 60, 61, 83 and 106 were `0x0040 0x0B00 0x8000 0x0000 0x7400 0x6000`. Capacity was 32768 sectors. This probe exercised only IDENTIFY through the monitor. The separate write test uses a disposable RAW image.

## References

- [T13 ATA/ATAPI-6 draft 3b, registers and command protocols](https://bos.asmhackers.net/docs/ata/docs/ata-atapi-6-3b.pdf)
- [QEMU IDE implementation, upstream](https://github.com/qemu/qemu/blob/master/hw/ide/core.c)
- [IDENTIFY fields for logical and physical sectors](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ata/ns-ata-_identify_device_data)
