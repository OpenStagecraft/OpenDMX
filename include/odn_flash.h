#ifndef OPEN_DMX_FLASH_H
#define OPEN_DMX_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ODN_FLASH_PAGE UINT32_C(0x800)
#define ODN_BOOT_INFO_ADDRESS UINT32_C(0x08001ff0)
#define ODN_BOOT_WATCHDOG_MAGIC UINT32_C(0x31474457)
#define ODN_APP_BASE UINT32_C(0x08002000)
#define ODN_APP_CAPACITY UINT32_C(0x1d800)
#define ODN_STAGE_BASE UINT32_C(0x08020000)
#define ODN_STAGE_RECORD (ODN_STAGE_BASE + ODN_APP_CAPACITY)
#define ODN_CONFIG_A UINT32_C(0x0803f000)
#define ODN_CONFIG_B UINT32_C(0x0803f800)
#define ODN_IMAGE_MAGIC UINT32_C(0x314e444f)
#define ODN_COMMITTED UINT16_C(0xa55a)

struct odn_image {
    uint32_t magic;
    uint32_t board;
    uint32_t size;
    uint32_t crc;
};

_Static_assert(sizeof(struct odn_image) == 16, "Firmware header layout");
_Static_assert(ODN_APP_BASE + ODN_APP_CAPACITY <= ODN_STAGE_BASE, "App and staging overlap");
_Static_assert(ODN_STAGE_RECORD + ODN_FLASH_PAGE <= ODN_CONFIG_A, "Staging and config overlap");

uint32_t odn_crc32(const void *data, size_t size);
bool odn_flash_erase(uint32_t address);
bool odn_flash_write(uint32_t address, const void *data, size_t size);
bool odn_image_header_valid(const struct odn_image *image);
bool odn_vectors_valid(uint32_t stored_at, uint32_t size);

#endif
