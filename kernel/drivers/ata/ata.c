
#include "kernel/drivers/ata/ata.h"
#include "kernel/arch/x86/asm_functions.h"
#include <stdint.h>

/* Primary ATA channel */
#define ATA_DATA        0x1F0
#define ATA_ERROR       0x1F1
#define ATA_SECTOR_CNT  0x1F2
#define ATA_LBA_LOW     0x1F3
#define ATA_LBA_MID     0x1F4
#define ATA_LBA_HIGH    0x1F5
#define ATA_DRIVE_HEAD  0x1F6
#define ATA_STATUS      0x1F7
#define ATA_COMMAND     0x1F7
#define ATA_ALT_STATUS  0x3F6

/* ATA commands */
#define ATA_CMD_READ_PIO    0x20
#define ATA_CMD_WRITE_PIO   0x30
#define ATA_CMD_CACHE_FLUSH 0xE7

/* Status register flags */
#define ATA_SR_BSY  0x80
#define ATA_SR_DRDY 0x40
#define ATA_SR_DF   0x20
#define ATA_SR_DRQ  0x08
#define ATA_SR_ERR  0x01

#define ATA_TIMEOUT 5000000
#define ATA_MAX_LBA 0x0FFFFFFF

/*
 * Short delay: approximately 400 ns.
 * Four alternate-status reads.
 */
static void ata_io_wait(void)
{
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
}

/*
 * Wait until BSY becomes zero.
 * Return -1 on timeout or device error.
 */
static int ata_wait_ready(void)
{
    uint32_t timeout = ATA_TIMEOUT;

    while (timeout--)
    {
        uint8_t status = inb(ATA_STATUS);

        if (status == 0xFF || status == 0x00)
            return -1;

        if (status & ATA_SR_BSY)
            continue;

        if (status & (ATA_SR_ERR | ATA_SR_DF))
            return -1;

        return 0;
    }

    return -1;
}

/*
 * Wait until the device requests data transfer.
 */
static int ata_wait_drq(void)
{
    uint32_t timeout = ATA_TIMEOUT;

    while (timeout--)
    {
        uint8_t status = inb(ATA_STATUS);

        if (status == 0xFF || status == 0x00)
            return -1;

        if (status & ATA_SR_BSY)
            continue;

        if (status & (ATA_SR_ERR | ATA_SR_DF))
            return -1;

        if (status & ATA_SR_DRQ)
            return 0;
    }

    return -1;
}

/*
 * Select Primary Master and prepare LBA28 address.
 */
static int ata_select_sector(uint32_t lba)
{
    if (lba > ATA_MAX_LBA)
        return -1;

    outb(
        ATA_DRIVE_HEAD,
        (uint8_t)(0xE0 | ((lba >> 24) & 0x0F))
    );

    ata_io_wait();

    if (ata_wait_ready() < 0)
        return -1;

    outb(ATA_SECTOR_CNT, 1);
    outb(ATA_LBA_LOW,  (uint8_t)(lba));
    outb(ATA_LBA_MID,  (uint8_t)(lba >> 8));
    outb(ATA_LBA_HIGH, (uint8_t)(lba >> 16));

    return 0;
}

/*
 * Read one 512-byte sector.
 */
int ata_read_sector(uint32_t lba, uint8_t *buffer)
{
    if (buffer == 0)
        return -1;

    if (ata_select_sector(lba) < 0)
        return -1;

    outb(ATA_COMMAND, ATA_CMD_READ_PIO);

    ata_io_wait();

    if (ata_wait_drq() < 0)
        return -1;

    uint16_t *ptr = (uint16_t *)buffer;

    for (int i = 0; i < 256; i++)
    {
        ptr[i] = inw(ATA_DATA);
    }

    ata_io_wait();

    if (ata_wait_ready() < 0)
        return -1;

    return 0;
}

/*
 * Write one 512-byte sector.
 */
int ata_write_sector(uint32_t lba, const uint8_t *buffer)
{
    if (buffer == 0)
        return -1;

    if (ata_select_sector(lba) < 0)
        return -1;

    outb(ATA_COMMAND, ATA_CMD_WRITE_PIO);

    ata_io_wait();

    if (ata_wait_drq() < 0)
        return -1;

    const uint16_t *ptr = (const uint16_t *)buffer;

    for (int i = 0; i < 256; i++)
    {
        outw(ATA_DATA, ptr[i]);
    }

    /*
     * Wait for the write operation to complete.
     */
    ata_io_wait();

    if (ata_wait_ready() < 0)
        return -1;

    /*
     * Flush the drive write cache.
     */
    outb(ATA_COMMAND, ATA_CMD_CACHE_FLUSH);

    ata_io_wait();

    if (ata_wait_ready() < 0)
        return -1;

    return 0;
}
