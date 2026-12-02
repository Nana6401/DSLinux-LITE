// SPDX-License-Identifier: GPL-2.0-only
#include <stdbool.h>
#include "ff.h"
#include "diskio.h"

struct dldi_interface {
    char type[4];
    unsigned features;
    bool (*startup)(void);
    bool (*inserted)(void);
    bool (*read)(LBA_t sector, unsigned count, void *buffer);
    bool (*write)(LBA_t sector, unsigned count, const void *buffer);
    bool (*clear)(void);
    bool (*shutdown)(void);
};

struct nds_sd_boot {
    unsigned magic, first_sector, sector_count;
};
#define SD_BOOT_MAGIC 0x4e445353u

#ifndef HOST_TEST
#define BOOT ((volatile struct nds_sd_boot *)0x02001fc0)
#define DRIVER ((const volatile struct dldi_interface *)0x02006060)
#define EXMEMCNT (*(volatile unsigned short *)0x04000204)
#else
extern const struct dldi_interface test_driver;
static struct nds_sd_boot test_boot;
#define BOOT (&test_boot)
#define DRIVER (&test_driver)
static unsigned short test_exmemcnt;
#define EXMEMCNT test_exmemcnt
#endif

static DSTATUS status;

DSTATUS disk_status(BYTE drive)
{
    return drive ? STA_NOINIT : status;
}

DSTATUS disk_initialize(BYTE drive)
{
    if (drive)
        return STA_NOINIT;
    if (DRIVER->startup() && DRIVER->inserted())
        status = 0;
    return status;
}

DRESULT disk_read(BYTE drive, BYTE *buffer, LBA_t sector, UINT count)
{
    if (disk_status(drive))
        return RES_NOTRDY;
    return DRIVER->read(sector, count, buffer) ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE drive, const BYTE *buffer, LBA_t sector, UINT count)
{
    if (disk_status(drive))
        return RES_NOTRDY;
    return DRIVER->write(sector, count, buffer) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE drive, BYTE command, void *buffer)
{
    (void)buffer;
    if (disk_status(drive))
        return RES_NOTRDY;
    return command == CTRL_SYNC ? RES_OK : RES_PARERR;
}

static unsigned le32(const BYTE *bytes)
{
    return (unsigned)bytes[0] | ((unsigned)bytes[1] << 8) |
           ((unsigned)bytes[2] << 16) | ((unsigned)bytes[3] << 24);
}

static bool volume_fits_partition(unsigned start, unsigned count, BYTE *sector)
{
    unsigned i;

    if (!start) /* FAT formatted directly on the card. */
        return true;
    if (disk_read(0, sector, 0, 1) != RES_OK ||
        sector[510] != 0x55 || sector[511] != 0xaa)
        return false;
    for (i = 0; i < 4; ++i) {
        const BYTE *entry = sector + 446 + 16 * i;

        if (le32(entry + 8) == start && count <= le32(entry + 12))
            return true;
    }
    return false;
}

static bool pass_volume(const FATFS *filesystem)
{
    _Alignas(4) BYTE sector[512];
    const unsigned start = filesystem->volbase;
    unsigned count;

    if (disk_read(0, sector, start, 1) != RES_OK)
        return false;
    count = (unsigned)sector[19] | ((unsigned)sector[20] << 8);
    if (!count)
        count = le32(sector + 32);
    if (!count || start > ~0u - (count - 1) ||
        !volume_fits_partition(start, count, sector))
        return false;
    BOOT->first_sector = start;
    BOOT->sector_count = count;
    BOOT->magic = SD_BOOT_MAGIC;
    return true;
}

__attribute__((section(".text.entry")))
int sd_prepare(void)
{
    static const char *const paths[] = {
        "/linux",
        "/linux/Packages",
        "/linux/DS",
    };
    FATFS filesystem;
    unsigned short ownership;
    FRESULT result;
    unsigned i;

    BOOT->magic = 0;

    /* Only Slot-1, directly callable read/write drivers are supported. */
    if ((DRIVER->features & 0x23) != 0x23 ||
        !DRIVER->startup || !DRIVER->inserted || !DRIVER->read || !DRIVER->write)
        return -1;

    ownership = EXMEMCNT;
    EXMEMCNT = ownership & ~(1u << 11);
    status = STA_NOINIT;
    result = f_mount(&filesystem, "", 1);
    if (result == FR_OK && !pass_volume(&filesystem))
        result = FR_DISK_ERR;
    for (i = 0; result == FR_OK && i < sizeof(paths) / sizeof(paths[0]); ++i) {
        FILINFO info;

        result = f_mkdir(paths[i]);
        if (result == FR_EXIST) {
            result = f_stat(paths[i], &info);
            if (result == FR_OK && !(info.fattrib & AM_DIR))
                result = FR_DENIED;
        }
    }
    f_mount(0, "", 0);
    if (!status && DRIVER->shutdown)
        DRIVER->shutdown();
    EXMEMCNT = ownership;
    return result;
}
