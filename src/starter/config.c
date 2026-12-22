#include "starter.h"

#include <stddef.h>

#include <libopencm3/cm3/scb.h>

#include "boards/board.h"
#include "odn_flash.h"
#include "odn_lighting_defaults.h"
#include "port_config_codec.h"
#include "input_forward.h"
#include <string.h>

enum { CONFIG_SCHEMA_OLD = 1, CONFIG_SCHEMA_PORTS = 2, CONFIG_SCHEMA_SCENES = 3, CONFIG_SCHEMA = 4, RESET_HOLD_MS = 750,
       PORT_BYTES = 2 + STARTER_PORT_COUNT * ODN_PORT_CONFIG_WIRE_SIZE };

struct config_record {
    uint32_t schema;
    uint32_t generation;
    struct node_config config;
    uint32_t crc;
    uint16_t commit;
};
struct config_record_v2 {
    uint32_t schema, generation;
    struct node_config config;
    uint8_t ports[PORT_BYTES];
    uint8_t reserved[2];
    uint32_t crc;
    uint16_t commit;
};
struct config_record_v3 {
    uint32_t schema, generation;
    struct node_config config;
    uint8_t ports[PORT_BYTES];
    uint8_t reserved[2];
    uint8_t scenes[STARTER_PORT_COUNT][512];
    uint32_t crc;
    uint16_t commit;
};
struct config_record_v4 {
    uint32_t schema, generation;
    struct node_config config;
    uint8_t ports[PORT_BYTES];
    uint8_t reserved[2];
    uint8_t scenes[STARTER_PORT_COUNT][512];
    struct odn_security_config security;
    uint32_t crc;
    uint16_t commit;
};
_Static_assert(sizeof(struct node_config) == 40 && offsetof(struct node_config, legacy_artpoll) == 38,
               "legacy discovery must retain the stored node configuration layout");
_Static_assert(offsetof(struct config_record_v3, scenes) == offsetof(struct config_record_v4, scenes), "scene layout changed");
_Static_assert(offsetof(struct config_record_v2, crc) == 96, "schema 2 layout");
_Static_assert(offsetof(struct config_record_v2, commit) == 100, "schema 2 commit layout");
_Static_assert(sizeof(struct config_record_v4) <= ODN_FLASH_PAGE, "configuration exceeds Flash page");

static const struct node_config defaults = {
    .name = "OpenDMXNode",
    .dhcp = 1,
};

struct node_config starter_config;
struct odn_port_config starter_port_settings[STARTER_PORT_COUNT];
static bool default_scenes;
struct odn_security_config starter_security;
static uint32_t active_page;
static uint32_t generation;
static bool reset_pending;
static uint32_t reset_at;

static void port_defaults(struct odn_port_config *ports)
{
    static const unsigned protocol[] = { ODN_PORT0_PROTOCOL, ODN_PORT1_PROTOCOL };
    static const unsigned universe[] = { ODN_PORT0_UNIVERSE, ODN_PORT1_UNIVERSE };
    static const unsigned merge[] = { ODN_PORT0_ARTNET_LTP, ODN_PORT1_ARTNET_LTP };
    static const unsigned loss[] = { ODN_PORT0_BLACKOUT_ON_LOSS, ODN_PORT1_BLACKOUT_ON_LOSS };
    static const uint32_t timeout[] = { ODN_PORT0_LOSS_TIMEOUT_MS, ODN_PORT1_LOSS_TIMEOUT_MS };
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        ports[i] = (struct odn_port_config){
            .enabled = protocol[i] != 0, .direction = ODN_PORT_OUTPUT,
            .protocol = protocol[i] == 2 ? ODN_PORT_SACN : ODN_PORT_ARTNET,
            .merge = protocol[i] == 2 ? ODN_PORT_HTP : merge[i], .loss = loss[i],
            .universe = universe[i], .slots = 512, .refresh_us = 25000,
            .loss_timeout_ms = timeout[i]
        };
    }
}

bool starter_port_settings_valid(const struct odn_port_config *ports)
{
    if (!odn_port_configs_valid(ports, STARTER_PORT_COUNT, STARTER_PORT_COUNT)) return false;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        uint32_t first = ports[i].input_destination >> 24;
        bool valid_destination = first > 0 && first < 224 && first != 127;
        if (ports[i].protocol == ODN_PORT_ARTNET && ports[i].input_destination == ODN_ARTNET_BROADCAST_DESTINATION)
            valid_destination = true;
        if ((ports[i].input_destination && !valid_destination) ||
            (ports[i].enabled && (ports[i].direction == ODN_PORT_INPUT || ports[i].switch_action == ODN_SWITCH_INPUT) &&
             ports[i].protocol == ODN_PORT_ARTNET && !valid_destination) ||
            (ports[i].switch_action != ODN_SWITCH_NONE && ports[i].switch_action != ODN_SWITCH_INPUT &&
             ports[i].switch_action != ODN_SWITCH_OUTPUT && ports[i].switch_action != ODN_SWITCH_BLACKOUT && ports[i].switch_action != ODN_SWITCH_IDENTIFY &&
             ports[i].switch_action != ODN_SWITCH_TEST && ports[i].switch_action != ODN_SWITCH_SCENE && ports[i].switch_action != ODN_SWITCH_LOCK) ||
            (ports[i].protocol == ODN_PORT_SACN && ports[i].merge != ODN_PORT_HTP)) return false;
    }
    /* A CID/universe pair represents one sACN source, so two independent
     * input ports must not simultaneously transmit that same identity. */
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i)
        for (unsigned j = i + 1; j < STARTER_PORT_COUNT; ++j)
            if (ports[i].enabled && ports[j].enabled && ports[i].protocol == ODN_PORT_SACN &&
                ports[j].protocol == ODN_PORT_SACN && ports[i].universe == ports[j].universe &&
                (ports[i].direction == ODN_PORT_INPUT || ports[i].switch_action == ODN_SWITCH_INPUT) &&
                (ports[j].direction == ODN_PORT_INPUT || ports[j].switch_action == ODN_SWITCH_INPUT)) return false;
    return true;
}

extern uint32_t sys_now(void);

static bool valid_host(uint32_t address)
{
    const uint32_t first = address >> 24;
    return first > 0 && first != 127 && first < 224;
}

static bool within_subnet(uint32_t address, uint32_t mask)
{
    const uint32_t host_bits = ~mask;
    const uint32_t host = address & host_bits;
    return host_bits <= 1 || (host != 0 && host != host_bits);
}

bool starter_config_valid(const struct node_config *config)
{
    size_t length = 0;
    for (; length < sizeof(config->name) && config->name[length] != '\0'; ++length) {
        const char c = config->name[length];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '-')) {
            return false;
        }
    }
    if (length == 0 || length == sizeof(config->name) || config->name[0] == '-' ||
        config->name[length - 1] == '-' || config->dhcp > 1 || config->auto_mode > 2 || config->legacy_artpoll > 1 ||
        (config->dhcp && config->auto_mode)) {
        return false;
    }
    if (config->dhcp || config->auto_mode) {
        return true;
    }
    const uint32_t mask = config->mask;
    const uint32_t host_bits = ~mask;
    return valid_host(config->ip) && mask != 0 && (host_bits & (host_bits + 1)) == 0 &&
           within_subnet(config->ip, mask) &&
           (config->gateway == 0 || (valid_host(config->gateway) &&
               ((config->gateway ^ config->ip) & mask) == 0 &&
               config->gateway != config->ip && within_subnet(config->gateway, mask)));
}

static bool record_valid(const struct config_record *record)
{
    return record->commit == ODN_COMMITTED && record->schema == CONFIG_SCHEMA_OLD &&
           record->crc == odn_crc32(record, offsetof(struct config_record, crc)) &&
           starter_config_valid(&record->config);
}

static bool page_valid(uint32_t page)
{
    const struct config_record *old = (const struct config_record *)page;
    if (old->schema == CONFIG_SCHEMA_OLD) return record_valid(old);
    const struct config_record_v2 *record = (const struct config_record_v2 *)page;
    struct odn_port_config ports[STARTER_PORT_COUNT];
    if (record->schema == CONFIG_SCHEMA_PORTS)
        return record->commit == ODN_COMMITTED && record->reserved[0] == 0 && record->reserved[1] == 0 &&
            record->crc == odn_crc32(record, offsetof(struct config_record_v2, crc)) &&
            starter_config_valid(&record->config) &&
            odn_port_configs_decode(ports, STARTER_PORT_COUNT, record->ports, sizeof record->ports) &&
            starter_port_settings_valid(ports);
    const struct config_record_v3 *scenes = (const struct config_record_v3 *)page;
    if (scenes->schema == CONFIG_SCHEMA_SCENES)
        return scenes->commit == ODN_COMMITTED && scenes->reserved[0] == 0 && scenes->reserved[1] == 0 &&
            scenes->crc == odn_crc32(scenes, offsetof(struct config_record_v3, crc)) &&
            starter_config_valid(&scenes->config) &&
            odn_port_configs_decode(ports, STARTER_PORT_COUNT, scenes->ports, sizeof scenes->ports) &&
            starter_port_settings_valid(ports);
    const struct config_record_v4 *current = (const struct config_record_v4 *)page;
    return current->schema == CONFIG_SCHEMA && current->commit == ODN_COMMITTED &&
        current->reserved[0] == 0 && current->reserved[1] == 0 &&
        current->crc == odn_crc32(current, offsetof(struct config_record_v4, crc)) &&
        starter_config_valid(&current->config) && odn_security_valid(&current->security) &&
        odn_port_configs_decode(ports, STARTER_PORT_COUNT, current->ports, sizeof current->ports) &&
        starter_port_settings_valid(ports);
}

void starter_config_load(void)
{
    active_page = 0;
    const struct config_record *a = (const struct config_record *)ODN_CONFIG_A;
    const struct config_record *b = (const struct config_record *)ODN_CONFIG_B;
    const bool a_valid = page_valid(ODN_CONFIG_A);
    const bool b_valid = page_valid(ODN_CONFIG_B);
    if (b_valid && (!a_valid || (int32_t)(b->generation - a->generation) > 0)) {
        active_page = ODN_CONFIG_B;
    } else if (a_valid) {
        active_page = ODN_CONFIG_A;
    }

    const struct config_record *latest = (const struct config_record *)active_page;
    starter_config = latest ? latest->config : defaults;
    generation = latest ? latest->generation : 0;
    port_defaults(starter_port_settings);
    default_scenes = false;
    memset(&starter_security, 0, sizeof starter_security);
    if (latest && (latest->schema == CONFIG_SCHEMA || latest->schema == CONFIG_SCHEMA_SCENES || latest->schema == CONFIG_SCHEMA_PORTS)) {
        const struct config_record_v2 *record = (const struct config_record_v2 *)latest;
        (void)odn_port_configs_decode(starter_port_settings, STARTER_PORT_COUNT,
                                      record->ports, sizeof record->ports);
        if (latest->schema == CONFIG_SCHEMA)
            starter_security = ((const struct config_record_v4 *)latest)->security;
    }
}

/* The active committed record is stable until the next save. Flash writes
 * quiesce lighting and keep the active page until the new record is committed. */
const uint8_t *starter_scene_levels(unsigned port)
{
    if (port >= STARTER_PORT_COUNT || !active_page || default_scenes) return NULL;
    const struct config_record_v3 *record = (const struct config_record_v3 *)active_page;
    if (record->schema != CONFIG_SCHEMA_SCENES && record->schema != CONFIG_SCHEMA) return NULL;
    return record->scenes[port];
}

/* The prefix has the deployed schema-4 layout through the first scene. */
struct config_prefix {
    uint32_t schema, generation;
    struct node_config config;
    uint8_t ports[PORT_BYTES];
    uint8_t reserved[2];
};
_Static_assert(sizeof(struct config_prefix) == offsetof(struct config_record_v4, scenes), "config prefix layout");
_Static_assert(offsetof(struct config_record_v4, security) % 2 == 0, "security alignment");

static const uint8_t zero_scene_chunk[64];

static bool equal_scene(const uint8_t *stored, const uint8_t *levels)
{
    if (levels) return memcmp(stored, levels, 512) == 0;
    for (unsigned i = 0; i < 512; ++i) if (stored[i]) return false;
    return true;
}

static bool write_scene(uint32_t address, const uint8_t *levels)
{
    if (levels) return odn_flash_write(address, levels, 512);
    for (unsigned offset = 0; offset < 512; offset += sizeof zero_scene_chunk)
        if (!odn_flash_write(address + offset, zero_scene_chunk, sizeof zero_scene_chunk)) return false;
    return true;
}

static bool save_all(const struct node_config *config, const struct odn_port_config *ports,
                     unsigned scene_port, const uint8_t *scene, const struct odn_security_config *security,
                     bool force_write)
{
    if (!starter_config_valid(config) || !starter_port_settings_valid(ports) || !odn_security_valid(security))
        return false;
    /* Never propagate scenes from a record that became corrupt after boot. */
    bool current_valid = false;
    if (active_page && !default_scenes) {
        current_valid = page_valid(active_page);
        if (!current_valid) return false;
    }
    const uint32_t page = active_page == ODN_CONFIG_A ? ODN_CONFIG_B : ODN_CONFIG_A;
    struct config_prefix prefix = { .schema = CONFIG_SCHEMA, .generation = generation + 1, .config = *config };
    const struct odn_security_config saved_security = *security;
    if (odn_port_configs_encode(prefix.ports, sizeof prefix.ports, ports, STARTER_PORT_COUNT) != sizeof prefix.ports)
        return false;
    const uint8_t *levels[STARTER_PORT_COUNT];
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        levels[i] = scene && i == scene_port ? scene : starter_scene_levels(i);
        /* A caller might retain a stale borrowed scene pointer across saves. */
        uintptr_t source = (uintptr_t)levels[i];
        if (source && source < (uintptr_t)page + ODN_FLASH_PAGE && source + 512 > page) return false;
    }
    const struct config_record_v4 *current = (const struct config_record_v4 *)active_page;
    if (!force_write && current_valid && current->schema == CONFIG_SCHEMA &&
        memcmp(&current->config, &prefix.config, sizeof prefix.config) == 0 &&
        memcmp(current->ports, prefix.ports, sizeof prefix.ports) == 0 &&
        memcmp(&current->security, &saved_security, sizeof saved_security) == 0) {
        bool unchanged = true;
        for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i)
            if (!equal_scene(current->scenes[i], levels[i])) unchanged = false;
        if (unchanged) return true;
    }
    /* Keep the old committed page intact. Each flash program verifies its
     * halfwords. CRC is calculated from the new page, and its commit marker is
     * written last. Flash reads stall during erase/program on this MCU. */
    if (!odn_flash_erase(page) || !odn_flash_write(page, &prefix, sizeof prefix)) return false;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i)
        if (!write_scene(page + offsetof(struct config_record_v4, scenes) + i * 512, levels[i])) return false;
    if (!odn_flash_write(page + offsetof(struct config_record_v4, security), &saved_security, sizeof saved_security))
        return false;
    const uint32_t crc = odn_crc32((const void *)page, offsetof(struct config_record_v4, crc));
    const uint16_t commit = ODN_COMMITTED;
    if (!odn_flash_write(page + offsetof(struct config_record_v4, crc), &crc, sizeof crc) ||
        !odn_flash_write(page + offsetof(struct config_record_v4, commit), &commit, sizeof commit) ||
        !page_valid(page)) return false;
    active_page = page;
    default_scenes = false;
    generation = prefix.generation;
    return true;
}

bool starter_config_save(const struct node_config *config)
{ return save_all(config, starter_port_settings, 0, NULL, &starter_security, false); }

bool starter_port_settings_save(const struct odn_port_config *ports)
{ return save_all(&starter_config, ports, 0, NULL, &starter_security, false); }

bool starter_scene_save(unsigned port, const uint8_t levels[512])
{
    if (port >= STARTER_PORT_COUNT || !levels ||
        !save_all(&starter_config, starter_port_settings, port, levels, &starter_security, false)) return false;
    return true;
}

bool starter_security_save(const struct odn_security_config *security)
{
    if (!security || !save_all(&starter_config, starter_port_settings, 0, NULL, security, false)) return false;
    starter_security = *security;
    return true;
}

void starter_check_reset_button(void)
{
    rcc_periph_clock_enable(RCC_GPIOE);
    gpio_set(BOARD_RESET_PORT, BOARD_RESET_PIN);
    gpio_set_mode(BOARD_RESET_PORT, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, BOARD_RESET_PIN);

    const uint32_t started = sys_now();
    while (!gpio_get(BOARD_RESET_PORT, BOARD_RESET_PIN)) {
        if (sys_now() - started >= RESET_HOLD_MS) {
            const uint32_t previous = active_page;
            starter_config = defaults;
            port_defaults(starter_port_settings);
            default_scenes = true;
            memset(&starter_security, 0, sizeof starter_security);
            if (save_all(&defaults, starter_port_settings, 0, NULL, &starter_security, true) && previous != 0) {
                odn_flash_erase(previous);
            }
            return;
        }
    }
}

bool starter_reset_pending(void)
{
    return reset_pending;
}

void starter_schedule_reset(uint32_t now)
{
    reset_at = now + 1500;
    reset_pending = true;
}

void starter_service(uint32_t now)
{
    if (reset_pending && (int32_t)(now - reset_at) >= 0) {
        scb_reset_system();
    }
}
