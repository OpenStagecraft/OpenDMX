#include "odn_flash.h"

#include <libopencm3/stm32/flash.h>

#include "boards/board.h"

/* Retain the selected profile's ID in the ELF without consuming flash.
 * Release tooling checks this symbol against the package profile. */
#define ODN_STRINGIFY_INNER(value) #value
#define ODN_STRINGIFY(value) ODN_STRINGIFY_INNER(value)
__asm__(".global odn_board_identity\n.set odn_board_identity, " ODN_STRINGIFY(ODN_BOARD_ID));

enum { FLASH_ERRORS = FLASH_SR_PGERR | FLASH_SR_WRPRTERR };

uint32_t odn_crc32(const void *data, size_t size)
{
    const uint8_t *bytes = data;
    uint32_t crc = UINT32_MAX;
    while (size-- != 0) {
        crc ^= *bytes++;
        for (unsigned int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
        }
    }
    return ~crc;
}

bool odn_flash_erase(uint32_t address)
{
    if (address < ODN_APP_BASE || address > ODN_CONFIG_B || address % ODN_FLASH_PAGE != 0) {
        return false;
    }
    flash_unlock();
    flash_clear_status_flags();
    flash_erase_page(address);
    const bool ok = !(FLASH_SR & FLASH_ERRORS);
    flash_lock();
    return ok;
}

bool odn_flash_write(uint32_t address, const void *data, size_t size)
{
    const uint32_t flash_end = ODN_CONFIG_B + ODN_FLASH_PAGE;
    if (address < ODN_APP_BASE || address >= flash_end || size > flash_end - address ||
        (address & 1) || (size & 1)) {
        return false;
    }
    const uint8_t *bytes = data;
    bool ok = true;
    flash_unlock();
    flash_clear_status_flags();
    for (size_t i = 0; i < size; i += 2) {
        const uint16_t word = bytes[i] | ((uint16_t)bytes[i + 1] << 8);
        if (word != UINT16_MAX) {
            flash_program_half_word(address + i, word);
        }
        if ((FLASH_SR & FLASH_ERRORS) || *(const volatile uint16_t *)(address + i) != word) {
            ok = false;
            break;
        }
    }
    flash_lock();
    return ok;
}

bool odn_image_header_valid(const struct odn_image *image)
{
    return image->magic == ODN_IMAGE_MAGIC && image->board == BOARD_ID &&
           image->size >= 0x150 && image->size <= ODN_APP_CAPACITY;
}

bool odn_vectors_valid(uint32_t stored_at, uint32_t size)
{
    const uint32_t *vectors = (const uint32_t *)stored_at;
    const uint32_t stack = vectors[0];
    const uint32_t entry = vectors[1] & ~UINT32_C(1);
    return (stack & 7) == 0 && stack > 0x20000000u && stack <= 0x20010000u &&
           (vectors[1] & 1) && entry >= ODN_APP_BASE && entry - ODN_APP_BASE < size;
}
