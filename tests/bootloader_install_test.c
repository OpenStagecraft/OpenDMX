#define _GNU_SOURCE
#include <assert.h>
void iwdg_reset(void) {}
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "odn_flash.h"
#include "install.h"

enum { IMAGE_SIZE = ODN_FLASH_PAGE + 50 };
static int operation, fail_at;
static uint8_t *ptr(uint32_t a) { return (uint8_t *)(uintptr_t)a; }
uint32_t odn_crc32(const void *data, size_t size)
{
    const uint8_t *p = data; uint32_t crc = UINT32_MAX;
    while (size--) { crc ^= *p++; for (int i = 0; i < 8; ++i)
        crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0); }
    return ~crc;
}
bool odn_image_header_valid(const struct odn_image *i)
{ return i->magic == ODN_IMAGE_MAGIC && i->board == 123 && i->size == IMAGE_SIZE; }
bool odn_vectors_valid(uint32_t address, uint32_t size)
{ return address == ODN_STAGE_BASE && size == IMAGE_SIZE && ptr(address)[0] == 0x42; }
bool odn_flash_erase(uint32_t address)
{
    assert(address == ODN_APP_BASE || address == ODN_APP_BASE + ODN_FLASH_PAGE || address == ODN_STAGE_RECORD);
    if (++operation == fail_at) return false;
    memset(ptr(address), 0xff, ODN_FLASH_PAGE); return true;
}
bool odn_flash_write(uint32_t address, const void *data, size_t size)
{
    assert(address >= ODN_APP_BASE && address + size <= ODN_APP_BASE + 2 * ODN_FLASH_PAGE);
    if (++operation == fail_at) { memcpy(ptr(address), data, size / 2); return false; }
    memcpy(ptr(address), data, size); return true;
}
static void setup(void)
{
    memset(ptr(ODN_APP_BASE), 0x11, 2 * ODN_FLASH_PAGE);
    memset(ptr(ODN_STAGE_BASE), 0xff, 2 * ODN_FLASH_PAGE);
    memset(ptr(ODN_STAGE_RECORD), 0xff, ODN_FLASH_PAGE);
    for (unsigned i = 0; i < IMAGE_SIZE; ++i) ptr(ODN_STAGE_BASE)[i] = (uint8_t)(i * 13);
    ptr(ODN_STAGE_BASE)[0] = 0x42;
    struct odn_image image = { ODN_IMAGE_MAGIC, 123, IMAGE_SIZE, odn_crc32(ptr(ODN_STAGE_BASE), IMAGE_SIZE) };
    memcpy(ptr(ODN_STAGE_RECORD), &image, sizeof image);
    uint16_t commit = ODN_COMMITTED;
    memcpy(ptr(ODN_STAGE_RECORD + sizeof image), &commit, sizeof commit);
    operation = fail_at = 0;
}
static uint16_t marker(void)
{ uint16_t n; memcpy(&n, ptr(ODN_STAGE_RECORD + sizeof(struct odn_image)), sizeof n); return n; }
int main(void)
{
    void *p = mmap((void *)(uintptr_t)0x08000000, 0x40000, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(p == (void *)(uintptr_t)0x08000000);
    setup();
    ptr(ODN_STAGE_RECORD + sizeof(struct odn_image))[0] = 0xff;
    assert(odn_bootloader_install_pending() && operation == 0);
    /* A committed image for another model must never erase the active app. */
    setup();
    ((struct odn_image *)ptr(ODN_STAGE_RECORD))->board = 124;
    assert(!odn_bootloader_install_pending() && operation == 0 && marker() == ODN_COMMITTED);
    for (unsigned i = 0; i < IMAGE_SIZE; ++i) assert(ptr(ODN_APP_BASE)[i] == 0x11);
    /* A corrupt staged image must not replace the previous application. */
    setup();
    *ptr(ODN_STAGE_BASE + 100) ^= 1;
    assert(!odn_bootloader_install_pending() && operation == 0 && marker() == ODN_COMMITTED);
    for (unsigned i = 0; i < IMAGE_SIZE; ++i) assert(ptr(ODN_APP_BASE)[i] == 0x11);
    for (int fail = 1; fail <= 5; ++fail) {
        setup(); fail_at = fail;
        assert(!odn_bootloader_install_pending());
        assert(marker() == ODN_COMMITTED);
        fail_at = operation = 0;
        assert(odn_bootloader_install_pending());
        assert(marker() != ODN_COMMITTED);
        assert(!memcmp(ptr(ODN_APP_BASE), ptr(ODN_STAGE_BASE), IMAGE_SIZE));
    }
    setup(); fail_at = 3;
    assert(!odn_bootloader_install_pending()); /* first page copied, second erase interrupted */
    *ptr(ODN_STAGE_BASE + 100) ^= 1;
    fail_at = operation = 0;
    assert(!odn_bootloader_install_pending() && marker() == ODN_COMMITTED && operation == 0);
    assert(munmap(p, 0x40000) == 0);
    puts("bootloader interrupted-install checks passed");
}
