#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "starter.h"
#include "odn_flash.h"

static int fail_op, operation, button_down;
static uint32_t tick;
uint32_t sys_now(void) { return tick++; }
void rcc_periph_clock_enable(int p) { (void)p; }
void gpio_set(int p, int n) { (void)p; (void)n; }
void gpio_set_mode(int p, int m, int c, int n) { (void)p; (void)m; (void)c; (void)n; }
int gpio_get(int p, int n) { (void)p; (void)n; return !button_down; }
void scb_reset_system(void) { assert(0); }
uint32_t odn_crc32(const void *data, size_t size)
{
    const uint8_t *p = data;
    uint32_t crc = UINT32_MAX;
    while (size--) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? UINT32_C(0xedb88320) : 0);
    }
    return ~crc;
}
bool odn_flash_erase(uint32_t address)
{
    assert(address == ODN_CONFIG_A || address == ODN_CONFIG_B);
    if (++operation == fail_op) return false;
    memset((void *)(uintptr_t)address, 0xff, ODN_FLASH_PAGE);
    return true;
}
bool odn_flash_write(uint32_t address, const void *data, size_t size)
{
    uint8_t *dst = (uint8_t *)(uintptr_t)address;
    const uint8_t *src = data;
    assert(address >= ODN_CONFIG_A && address + size <= ODN_CONFIG_B + ODN_FLASH_PAGE);
    if (++operation == fail_op) {
        /* Model power loss after a partial halfword-aligned program. */
        size = (size / 4) * 2;
        for (size_t i = 0; i < size; ++i) dst[i] &= src[i];
        return false;
    }
    for (size_t i = 0; i < size; ++i) { assert((dst[i] & src[i]) == src[i]); dst[i] &= src[i]; }
    return true;
}
static struct node_config named(const char *name)
{
    struct node_config c = { .dhcp = 1 };
    strcpy(c.name, name);
    return c;
}
/* Schema 1 is the deployed binary layout, including its explicit padding. */
struct schema1_record {
    uint32_t schema, generation;
    struct node_config config;
    uint32_t crc;
    uint16_t commit;
};
static void seed(uint32_t page, uint32_t generation, struct node_config c)
{
    struct schema1_record r = { .schema = 1, .generation = generation,
                                .config = c, .commit = ODN_COMMITTED };
    r.crc = odn_crc32(&r, offsetof(struct schema1_record, crc));
    memcpy((void *)(uintptr_t)page, &r, sizeof r);
}
static void reload(const char *name)
{
    starter_config_load();
    assert(strcmp(starter_config.name, name) == 0);
}
static void reset_flash(void)
{
    memset((void *)(uintptr_t)ODN_CONFIG_A, 0xff, 2 * ODN_FLASH_PAGE);
    fail_op = operation = 0;
    reload("OpenDMXNode");
}
int main(void)
{
    void *p = mmap((void *)(uintptr_t)ODN_CONFIG_A, 2 * ODN_FLASH_PAGE,
                   PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(p == (void *)(uintptr_t)ODN_CONFIG_A);
    reset_flash();
    struct node_config a = named("First"), b = named("Second"), invalid = named("bad-name-");
    assert(!starter_config_save(&invalid));
    assert(starter_config_save(&a));
    reload("First");
    for (int failure = 1; failure <= 3; ++failure) {
        operation = 0; fail_op = failure;
        assert(!starter_config_save(&b));
        reload("First");
    }
    operation = fail_op = 0;
    assert(starter_config_save(&b));
    reload("Second");
    /* The newer record must be rejected on data corruption. */
    ((uint8_t *)(uintptr_t)ODN_CONFIG_B)[8] ^= 1;
    reload("First");
    /* Generation comparison crosses UINT32_MAX correctly. */
    reset_flash();
    seed(ODN_CONFIG_A, UINT32_MAX, a);
    seed(ODN_CONFIG_B, 0, b);
    reload("Second");
    operation = fail_op = 0;
    assert(starter_config_save(&a));
    reload("First");
    reset_flash();
    assert(starter_config_save(&a)); reload("First");
    /* A held reset persists defaults and removes the older record. */
    operation = fail_op = 0; button_down = 1; tick = 0;
    starter_check_reset_button(); button_down = 0;
    reload("OpenDMXNode");
    /* Failed reset save selects defaults for this boot, but preserves old storage. */
    reset_flash();
    assert(starter_config_save(&a)); reload("First");
    operation = 0; fail_op = 1; button_down = 1; tick = 0;
    starter_check_reset_button(); button_down = 0;
    assert(strcmp(starter_config.name, "OpenDMXNode") == 0);
    reload("First");
    /* A failed cleanup erase leaves both records; the committed default wins. */
    operation = 0; fail_op = 4; button_down = 1; tick = 0;
    starter_check_reset_button(); button_down = 0;
    reload("OpenDMXNode");
    /* Load an existing schema-1 static address, then migrate only on save. */
    reset_flash();
    a.dhcp = 0; a.ip = UINT32_C(0x0201020a); a.mask = UINT32_C(0xff000000);
    seed(ODN_CONFIG_A, 9, a); reload("First");
    assert(starter_config.ip == a.ip && starter_config.dhcp == 0);
    assert(starter_port_settings[0].protocol == ODN_PORT_ARTNET && starter_port_settings[0].universe == 0);
    struct odn_port_config new_ports[STARTER_PORT_COUNT];
    memcpy(new_ports, starter_port_settings, sizeof new_ports);
    new_ports[0].protocol = ODN_PORT_SACN; new_ports[0].universe = 23;
    new_ports[0].loss = ODN_PORT_SCENE;
    new_ports[0].switch_action = ODN_SWITCH_IDENTIFY;
    new_ports[1].enabled = false;
    for (int failure = 1; failure <= 3; ++failure) {
        operation = 0; fail_op = failure;
        assert(!starter_port_settings_save(new_ports));
        reload("First");
        assert(starter_config.ip == a.ip && starter_port_settings[0].protocol == ODN_PORT_ARTNET);
    }
    operation = fail_op = 0;
    assert(starter_port_settings_save(new_ports));
    reload("First");
    assert(starter_config.ip == a.ip && starter_port_settings[0].protocol == ODN_PORT_SACN);
    assert(starter_port_settings[0].universe == 23 && !starter_port_settings[1].enabled &&
           starter_port_settings[0].switch_action == ODN_SWITCH_IDENTIFY && starter_port_settings[0].loss == ODN_PORT_SCENE);
    struct node_config changed = starter_config;
    strcpy(changed.name, "Renamed");
    assert(starter_config_save(&changed)); reload("Renamed");
    assert(starter_port_settings[0].universe == 23 && !starter_port_settings[1].enabled);
    uint8_t scene[512] = {12, 34, 56}; scene[511] = 78;
    operation = 0; fail_op = 2;
    assert(!starter_scene_save(1, scene));
    assert(starter_scenes[1][1] == 0); reload("Renamed");
    assert(starter_scenes[1][1] == 0);
    operation = fail_op = 0;
    assert(starter_scene_save(1, scene));
    assert(starter_scenes[1][1] == 12 && starter_scenes[1][512] == 78);
    reload("Renamed");
    assert(starter_scenes[1][0] == 0 && starter_scenes[1][1] == 12 && starter_scenes[1][512] == 78);
    uint8_t salt[ODN_SECURITY_SALT_SIZE] = {1}, key[ODN_SECURITY_KEY_SIZE] = {2};
    struct odn_security_config secured;
    assert(odn_security_create(&secured, salt, key));
    operation = 0; fail_op = 2;
    assert(!starter_security_save(&secured) && !starter_security.enabled);
    operation = fail_op = 0;
    assert(starter_security_save(&secured) && starter_security.enabled);
    reload("Renamed");
    assert(starter_security.enabled && odn_security_check(&starter_security, key));
    assert(starter_scenes[1][1] == 12 && starter_scenes[1][512] == 78);
    new_ports[0].direction = ODN_PORT_INPUT;
    assert(starter_port_settings_save(new_ports)); /* sACN multicast by default */
    new_ports[0].input_destination = 0x02010203;
    assert(starter_port_settings_save(new_ports));
    new_ports[0].protocol = ODN_PORT_ARTNET;
    assert(starter_port_settings_save(new_ports));
    reload("Renamed");
    assert(starter_port_settings[0].direction == ODN_PORT_INPUT && starter_port_settings[0].input_destination == 0x02010203);
    new_ports[0].direction = ODN_PORT_OUTPUT; new_ports[0].switch_action = ODN_SWITCH_INPUT;
    assert(starter_port_settings_save(new_ports));
    new_ports[0].protocol = ODN_PORT_SACN;
    assert(starter_port_settings_save(new_ports));
    operation = fail_op = 0; button_down = 1; tick = 0;
    starter_check_reset_button(); button_down = 0; reload("OpenDMXNode");
    assert(starter_config.dhcp && starter_port_settings[0].protocol == ODN_PORT_ARTNET &&
           starter_port_settings[0].universe == 0 && starter_port_settings[1].enabled);
    assert(starter_scenes[1][1] == 0 && starter_scenes[1][512] == 0);
    assert(!starter_security.enabled);
    struct node_config automatic = starter_config;
    automatic.dhcp = 0; automatic.auto_mode = 1;
    assert(starter_config_valid(&automatic) && starter_config_save(&automatic));
    reload("OpenDMXNode");
    assert(!starter_config.dhcp && starter_config.auto_mode == 1);
    automatic.auto_mode = 2;
    assert(starter_config_valid(&automatic) && starter_config_save(&automatic));
    reload("OpenDMXNode"); assert(starter_config.auto_mode == 2);
    automatic.dhcp = 1; assert(!starter_config_valid(&automatic));
    automatic.dhcp = 0; automatic.auto_mode = 3; assert(!starter_config_valid(&automatic));
    assert(munmap(p, 2 * ODN_FLASH_PAGE) == 0);
    puts("configuration persistence tests passed");
}
