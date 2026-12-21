#include "ata.h"
#include <stdint.h>
#include "asm_functions.h"

#define ATA_DATA       0X1F0
#define ATA_ERROR      0X1F1
#define ATA_SECTOR_CNT 0X1F2
#define ATA_LBA_LOW    0X1F3
#define ATA_LBA_MID    0X1F4
#define ATA_LBA_HIGH   0X1F5
#define ATA_DRIVE_HEAD 0X1F6
#define ATA_STATUS     0X1F7
#define ATA_COMMAND    0X1F7

#define ATA_CMD_READ_PIO    0X20
#define ATA_CMD_WRITE_PIO   0X30
#define ATA_CMD_CACHE_FLUSH 0XE7

#define ATA_SR_BSY 0X80
#define ATA_SR_DRQ 0X08
#define ATA_SR_ERR 0X01

static int ata_wait_bsy(void) {
    uint32_t timeout = 1000000;
    while ((inb(ATA_STATUS) & ATA_SR_BSY) && timeout > 0) {
        timeout--;
    }
    return (timeout == 0) ? -1 : 0;
}

static int ata_wait_drq(void) {
    uint32_t timeout = 1000000;
    while (timeout > 0) {
        uint8_t status = inb(ATA_STATUS);
        if (status & ATA_SR_ERR) return -1;
        if (status & ATA_SR_DRQ) return 0;
        timeout--;
    }
    return -1;
}

int ata_read_sector(uint32_t lba, uint8_t *buffer) {
    uint8_t st = inb(ATA_STATUS);
    if (st == 0xFF || st == 0x00) return -1;
    if (ata_wait_bsy() < 0) return -1;

    outb(ATA_DRIVE_HEAD, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECTOR_CNT, 1);
    outb(ATA_LBA_LOW,  (uint8_t)(lba & 0xFF));
    outb(ATA_LBA_MID,  (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_LBA_HIGH, (uint8_t)((lba >> 16) & 0xFF));
    outb(ATA_COMMAND,  ATA_CMD_READ_PIO);

    if (ata_wait_bsy() < 0) return -1;
    if (ata_wait_drq() < 0) return -1;

    uint16_t *ptr = (uint16_t *)buffer;
    for (int i = 0; i < 256; i++) {
        ptr[i] = inw(ATA_DATA);
    }

    return 0;
}

int ata_write_sector(uint32_t lba, const uint8_t *buffer) {
    uint8_t st = inb(ATA_STATUS);
    if (st == 0xFF || st == 0x00) return -1;

    if (ata_wait_bsy() < 0) return -1;

    outb(ATA_DRIVE_HEAD, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECTOR_CNT, 1);
    outb(ATA_LBA_LOW,  (uint8_t)(lba & 0xFF));
    outb(ATA_LBA_MID,  (uint8_t)((lba >> 8) & 0xFF));
    outb(ATA_LBA_HIGH, (uint8_t)((lba >> 16) & 0xFF));
    outb(ATA_COMMAND,  ATA_CMD_WRITE_PIO);

    if (ata_wait_bsy() < 0) return -1;
    if (ata_wait_drq() < 0) return -1;

    const uint16_t *ptr = (const uint16_t *)buffer;
    for (int i = 0; i < 256; i++) {
        outw(ATA_DATA, ptr[i]);
    }

    outb(ATA_COMMAND, ATA_CMD_CACHE_FLUSH);
    if (ata_wait_bsy() < 0) return -1;

    return 0;
}
