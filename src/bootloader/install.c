#include "install.h"
#include "odn_flash.h"
#include <libopencm3/stm32/iwdg.h>

bool odn_bootloader_install_pending(void)
{
    const struct odn_image *record = (const struct odn_image *)ODN_STAGE_RECORD;
    const uint16_t *commit = (const uint16_t *)(ODN_STAGE_RECORD + sizeof(*record));
    if (*commit != ODN_COMMITTED) return true;
    iwdg_reset();
    const struct odn_image image = *record;
    /* The active app may be a partial copy from an earlier boot. Preserve the
     * marker and stop if the committed staging image can no longer be trusted. */
    if (!odn_image_header_valid(&image) || !odn_vectors_valid(ODN_STAGE_BASE, image.size) ||
        odn_crc32((const void *)ODN_STAGE_BASE, image.size) != image.crc) return false;
    for (uint32_t offset = 0; offset < image.size; offset += ODN_FLASH_PAGE) {
        iwdg_reset();
        const uint32_t remaining = image.size - offset;
        const uint32_t size = remaining < ODN_FLASH_PAGE ? remaining : ODN_FLASH_PAGE;
        if (!odn_flash_erase(ODN_APP_BASE + offset) ||
            !odn_flash_write(ODN_APP_BASE + offset, (const void *)(ODN_STAGE_BASE + offset),
                             (size + 1) & ~UINT32_C(1))) return false;
    }
    iwdg_reset();
    if (odn_crc32((const void *)ODN_APP_BASE, image.size) != image.crc) return false;
    return odn_flash_erase(ODN_STAGE_RECORD);
}
