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

#ifndef HOST_TEST
#define DRIVER ((const volatile struct dldi_interface *)0x02006060)
#define EXMEMCNT (*(volatile unsigned short *)0x04000204)
#else
extern const struct dldi_interface test_driver;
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

__attribute__((section(".text.entry")))
int sd_prepare(void)
{
    static const char *const paths[] = {
        "/linux",
#define DIRECTORY(path, mode) "/linux" path,
#include "layout.def"
#undef DIRECTORY
        "/linux/Package",
    };
    FATFS filesystem;
    unsigned short ownership;
    FRESULT result;
    unsigned i;

    /* Only Slot-1, directly callable read/write drivers are supported. */
    if ((DRIVER->features & 0x23) != 0x23 ||
        !DRIVER->startup || !DRIVER->inserted || !DRIVER->read || !DRIVER->write)
        return -1;

    ownership = EXMEMCNT;
    EXMEMCNT = ownership & ~(1u << 11);
    status = STA_NOINIT;
    result = f_mount(&filesystem, "", 1);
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
