#ifndef HOUSTON_DRIVERS_ATA_H
#define HOUSTON_DRIVERS_ATA_H

#include <stdint.h>

#define ATA_SECTOR_SIZE 512u

/* Compare explicitly with ATA_OK. Zero means success. */
enum ata_result {
    ATA_OK = 0,
    ATA_ERR_INVALID_ARGUMENT,
    ATA_ERR_NO_DEVICE,
    ATA_ERR_OUT_OF_RANGE,
    ATA_ERR_UNSUPPORTED,
    ATA_ERR_TIMEOUT,
    ATA_ERR_DEVICE_FAULT,
    ATA_ERR_COMMAND_FAILED,
    ATA_ERR_OFFLINE
};

/* Probe the primary master once from Boot with PIT interrupts enabled. */
enum ata_result ata_init(void);

/* Usable 512-byte LBA28 sectors, or zero when offline. */
uint32_t ata_sector_count(void);

/* Single caller with PIT interrupts enabled. Provide ATA_SECTOR_SIZE writable
 * bytes. Failure leaves the buffer unchanged. Device errors take it offline. */
enum ata_result ata_read_sector(uint32_t lba, void *buffer);

/* Same caller requirements. Supply ATA_SECTOR_SIZE readable bytes.
 * Success includes FLUSH CACHE. On device failure the sector may have
 * changed and the disk is offline. Never retry automatically. */
enum ata_result ata_write_sector(uint32_t lba, const void *buffer);

#endif
