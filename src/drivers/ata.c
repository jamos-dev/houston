/* QEMU PC primary IDE channel, device 0, polling only. */
#include <stdbool.h>
#include "drivers/ata.h"
#include "arch/i386/io.h"
#include "arch/i386/pit.h"
#include "kernel/console/printk.h"
#include "lib/string.h"

#define ATA_DATA       0x1F0
#define ATA_ERROR      0x1F1
#define ATA_FEATURES   0x1F1
#define ATA_COUNT      0x1F2
#define ATA_LBA_LOW    0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HIGH   0x1F5
#define ATA_DEVICE     0x1F6
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7
#define ATA_ALT_STATUS 0x3F6
#define ATA_CONTROL    0x3F6

#define ATA_BSY  0x80
#define ATA_DRDY 0x40
#define ATA_DF   0x20
#define ATA_DRQ  0x08
#define ATA_ERR  0x01

#define ATA_NIEN     0x02
#define ATA_MASTER   0xA0
#define ATA_IDENTIFY 0xEC
#define ATA_LBA      0x40 /* Device register LBA mode. */
#define ATA_READ     0x20 /* READ SECTORS, LBA28. */

#define ATA_WRITE    0x30 /* WRITE SECTORS, LBA28. */
#define ATA_FLUSH    0xE7 /* FLUSH CACHE, no data phase. */

/* Per-phase limits for an already initialized QEMU controller. */
#define WAIT_TICKS (2u * PIT_HZ)
#define FLUSH_TICKS (60u * PIT_HZ) /* Cache flush may exceed 30 seconds. */
#define POLL_LIMIT  1000000u

static uint32_t sectors;
static bool flush_supported;
static enum ata_result disk_state = ATA_ERR_NO_DEVICE;

uint32_t ata_sector_count(void)
{
    return sectors;
}

enum phase { IDLE, SELECTED, DATA_READY, COMPLETE, FLUSH_COMPLETE, WRITE_COMPLETE };

static void settle(void)
{
    /* Conventional status delay for QEMU, not calibrated for real hardware. */
    for (unsigned i = 0; i < 4; ++i)
        (void)inb(ATA_ALT_STATUS);
}

static enum ata_result wait_status(enum phase phase)
{
    uint32_t start = pit_get_ticks();
    uint32_t last_tick = start;
    uint32_t budget = phase == FLUSH_COMPLETE ? FLUSH_TICKS : WAIT_TICKS;
    uint8_t status = 0;

    for (unsigned polls = 0; polls < POLL_LIMIT; ++polls) {
        uint32_t now = pit_get_ticks();
        /* Allow a long flush while the clock advances, even on fast CPUs. */
        if (phase == FLUSH_COMPLETE && now != last_tick) {
            polls = 0;
            last_tick = now;
        }
        if (now - start >= budget)
            break;

        bool finishing = phase == COMPLETE || phase == WRITE_COMPLETE ||
                         phase == FLUSH_COMPLETE;
        status = inb(finishing ? ATA_STATUS : ATA_ALT_STATUS);
        /* Firmware may have left an absent slave selected (status zero). */
        if (status == 0xFF || (status == 0 && phase != IDLE))
            return ATA_ERR_NO_DEVICE;
        if (status & ATA_BSY)
            continue;

        /* ERR can belong to a firmware command before the first command. */
        bool before_command = phase == IDLE || phase == SELECTED;
        if ((status & ATA_DF) || (!before_command && (status & ATA_ERR))) {
            printk("[ATA] phase=%u Status=%02x", (unsigned)phase, (unsigned)status);
            if (status & ATA_ERR)
                printk(" Error=%02x", (unsigned)inb(ATA_ERROR));
            printk("\n");
            return (status & ATA_DF) ? ATA_ERR_DEVICE_FAULT : ATA_ERR_COMMAND_FAILED;
        }
        if (before_command) {
            if (!(status & ATA_DRQ) && (phase == IDLE || (status & ATA_DRDY)))
                return ATA_OK;
            continue;
        }

        /* The next command after WRITE is FLUSH CACHE. */
        if (phase == WRITE_COMPLETE && !(status & ATA_DRDY))
            continue;
        if (phase == DATA_READY ? (status & ATA_DRQ) : !(status & ATA_DRQ))
            return ATA_OK;
    }

    printk("[ATA] Timeout, phase=%u Status=%02x\n",
           (unsigned)phase, (unsigned)status);
    return ATA_ERR_TIMEOUT;
}

static enum ata_result select_device(uint8_t device)
{
    enum ata_result result = wait_status(IDLE);
    if (result != ATA_OK)
        return result;
    outb(ATA_DEVICE, device);
    settle();
    return wait_status(SELECTED);
}

/* Both IDENTIFY and a single READ transfer one 256-word block. */
static enum ata_result receive_block(uint8_t command, uint16_t *words)
{
    outb(ATA_COMMAND, command);
    settle();
    enum ata_result result = wait_status(DATA_READY);
    if (result != ATA_OK)
        return result;

    for (unsigned i = 0; i < ATA_SECTOR_SIZE / sizeof(uint16_t); ++i)
        words[i] = inw(ATA_DATA);
    settle();
    return wait_status(COMPLETE);
}

static enum ata_result identify(void)
{
    uint16_t id[256]; /* IDENTIFY always transfers 512 bytes. */
    sectors = 0;
    flush_supported = false;
    enum ata_result result = select_device(ATA_MASTER);
    if (result != ATA_OK)
        return result;

    outb(ATA_CONTROL, ATA_NIEN);
    outb(ATA_COUNT, 0);
    outb(ATA_LBA_LOW, 0);
    outb(ATA_LBA_MID, 0);
    outb(ATA_LBA_HIGH, 0);
    result = receive_block(ATA_IDENTIFY, id);
    if (result != ATA_OK)
        return result;

    /* Word 0 bit 15 marks a non-ATA device. Word 49 bit 9 advertises LBA. */
    if ((id[0] & 0x8000) || !(id[49] & 0x0200)) {
        printk("[ATA] Unsupported device or missing LBA\n");
        return ATA_ERR_UNSUPPORTED;
    }
    /* Valid word 106 (bits 15:14 = 01), bit 12 means >256 words. */
    if ((id[106] & 0xC000) == 0x4000 && (id[106] & 0x1000)) {
        printk("[ATA] Unsupported logical sector size\n");
        return ATA_ERR_UNSUPPORTED;
    }

    uint32_t count = id[60] | ((uint32_t)id[61] << 16);
    if (!count || count > (1u << 28)) {
        printk("[ATA] Invalid LBA28 capacity\n");
        return ATA_ERR_UNSUPPORTED;
    }
    /* Word 83 is valid with bits 15:14 = 01. Bit 12 advertises FLUSH CACHE. */
    flush_supported = (id[83] & 0xC000) == 0x4000 && (id[83] & 0x1000);
    sectors = count;
    return ATA_OK;
}

enum ata_result ata_init(void)
{
    enum ata_result result = identify();
    disk_state = result;
    if (result != ATA_OK && result != ATA_ERR_NO_DEVICE && result != ATA_ERR_UNSUPPORTED) {
        disk_state = ATA_ERR_OFFLINE;
        printk("[ATA] IDENTIFY failed, disk offline\n");
    }
    return result;
}

static enum ata_result validate_request(uint32_t lba, const void *buffer)
{
    if (!buffer)
        return ATA_ERR_INVALID_ARGUMENT;
    if (disk_state != ATA_OK)
        return disk_state;
    if (lba >= sectors)
        return ATA_ERR_OUT_OF_RANGE;
    return ATA_OK;
}

static enum ata_result offline(enum ata_result cause, const char *command, uint32_t lba)
{
    sectors = 0;
    disk_state = ATA_ERR_OFFLINE;
    printk("[ATA] %s failed, LBA=%u, disk offline\n", command, lba);
    return cause;
}

static enum ata_result prepare_sector(uint32_t lba)
{
    /* Device bits 3:0 hold LBA bits 27:24. */
    enum ata_result result = select_device(ATA_MASTER | ATA_LBA | (lba >> 24));
    if (result != ATA_OK)
        return result;

    outb(ATA_FEATURES, 0);
    outb(ATA_COUNT, 1);
    outb(ATA_LBA_LOW, (uint8_t)lba);
    outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
    outb(ATA_LBA_HIGH, (uint8_t)(lba >> 16));
    return ATA_OK;
}

enum ata_result ata_read_sector(uint32_t lba, void *buffer)
{
    uint16_t words[ATA_SECTOR_SIZE / sizeof(uint16_t)];
    enum ata_result result = validate_request(lba, buffer);
    if (result != ATA_OK)
        return result;

    result = prepare_sector(lba);
    if (result == ATA_OK)
        result = receive_block(ATA_READ, words);
    if (result != ATA_OK)
        return offline(result, "READ SECTORS", lba);

    /* i386 is little-endian. Publish only a completed transfer. */
    memcpy(buffer, words, sizeof(words));
    return ATA_OK;
}

enum ata_result ata_write_sector(uint32_t lba, const void *buffer)
{
    enum ata_result result = validate_request(lba, buffer);
    if (result != ATA_OK)
        return result;
    if (!flush_supported)
        return ATA_ERR_UNSUPPORTED;

    result = prepare_sector(lba);
    if (result != ATA_OK)
        return offline(result, "WRITE SECTORS", lba);
    outb(ATA_COMMAND, ATA_WRITE);
    settle();
    result = wait_status(DATA_READY);
    if (result != ATA_OK)
        return offline(result, "WRITE SECTORS", lba);

    /* Assemble little-endian words even for an unaligned source buffer. */
    const uint8_t *bytes = buffer;
    for (unsigned i = 0; i < ATA_SECTOR_SIZE; i += 2)
        outw(ATA_DATA, bytes[i] | ((uint16_t)bytes[i + 1] << 8));
    settle();
    result = wait_status(WRITE_COMPLETE);
    if (result != ATA_OK)
        return offline(result, "WRITE SECTORS", lba);

    outb(ATA_COMMAND, ATA_FLUSH);
    settle();
    result = wait_status(FLUSH_COMPLETE);
    if (result != ATA_OK)
        return offline(result, "FLUSH CACHE", lba);
    return ATA_OK;
}
