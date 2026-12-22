#include <stdio.h>
#include <string.h>

#include <lwip/apps/fs.h>
#include <lwip/apps/httpd.h>
#include <lwip/stats.h>
#include <mbedtls/platform_util.h>
#include <lwip/mem.h>
#include <lwip/sys.h>
#include <lwip/netif.h>
#include <lwip/inet.h>

#include "boards/board.h"
#include "odn_flash.h"
#include "starter.h"
#include "sacn_router.h"
#include "artnet_router.h"
#include "network_address.h"
#include "odn_artnet_identity.h"
#include "../network/diagnostics.h"
#include "../network/c_heap.h"
#include "../network/network_change.h"
#include "../network/artnet_udp.h"
#include "../network/artnet_discovery.h"
#include "../network/sacn_udp.h"
#include "switches.h"
#include "input.h"
#include "identify.h"
#ifdef ODN_DEBUG
#include "../dmx/stm32_rx.h"
#endif

#ifndef ODN_STARTER_VERSION
#ifdef ODN_DEBUG
#define ODN_STARTER_VERSION "0.1.0-alpha.3-debug"
#else
#define ODN_STARTER_VERSION "0.1.0-alpha.3"
#endif
#endif

enum { FORM_LIMIT = 320, UPLOAD_BLOCK = 512 };
enum request_kind { REQUEST_CONFIG, REQUEST_PORTS, REQUEST_UPDATE, REQUEST_REBOOT, REQUEST_SCENE0, REQUEST_SCENE1, REQUEST_CAPTURE0, REQUEST_CAPTURE1, REQUEST_SECURITY, REQUEST_AUTH_CHECK, REQUEST_IDENTIFY };

static struct {
    void *connection;
    enum request_kind kind;
    size_t expected;
    size_t received;
    bool failed;
    char form[FORM_LIMIT + 1];
    struct odn_image image;
    size_t written;
    size_t buffered;
    uint8_t block[UPLOAD_BLOCK];
} post;

_Static_assert(ODN_FLASH_PAGE % UPLOAD_BLOCK == 0, "Upload buffers divide pages");
_Static_assert(BOARD_DMX_PORT_COUNT == 2, "Port overview requires a two-port board");

static bool ipv4_parse(const char *value, uint32_t *address)
{
    uint32_t result = 0;
    for (unsigned int octet = 0; octet < 4; ++octet) {
        unsigned int number = 0;
        unsigned int digits = 0;
        while (*value >= '0' && *value <= '9' && digits < 3) {
            number = number * 10 + (*value++ - '0');
            ++digits;
        }
        if (digits == 0 || number > 255 || *value != (octet < 3 ? '.' : '\0')) {
            return false;
        }
        result = (result << 8) | number;
        ++value;
    }
    *address = result;
    return true;
}

static bool parse_config(char *body, struct node_config *config)
{
    enum { NAME = 1, DHCP = 2, IP = 4, MASK = 8, GATEWAY = 16, MODE = 32, ARTPOLL = 64 };
    unsigned int seen = 0;
    unsigned mode = 0;
    while (*body) {
        char *part = body;
        char *end = strchr(part, '&');
        if (end) {
            *end = '\0';
            body = end + 1;
        } else {
            body = part + strlen(part);
        }
        char *value = strchr(part, '=');
        if (!value) {
            return false;
        }
        *value++ = '\0';
        unsigned int field;
        if (strcmp(part, "name") == 0 && strlen(value) < sizeof(config->name)) {
            strcpy(config->name, value);
            field = NAME;
        } else if (strcmp(part, "dhcp") == 0 && (strcmp(value, "0") == 0 || strcmp(value, "1") == 0)) {
            config->dhcp = value[0] - '0';
            field = DHCP;
        } else if (strcmp(part, "mode") == 0 && value[0] >= '0' && value[0] <= '3' && value[1] == '\0') {
            mode = (unsigned)(value[0] - '0'); field = MODE;
        } else if (strcmp(part, "artpoll") == 0 && (strcmp(value, "0") == 0 || strcmp(value, "1") == 0)) {
            config->legacy_artpoll = (uint8_t)(value[0] - '0'); field = ARTPOLL;
        } else if (strcmp(part, "ip") == 0 && ipv4_parse(value, &config->ip)) {
            field = IP;
        } else if (strcmp(part, "mask") == 0 && ipv4_parse(value, &config->mask)) {
            field = MASK;
        } else if (strcmp(part, "gateway") == 0 && ipv4_parse(value, &config->gateway)) {
            field = GATEWAY;
        } else {
            return false;
        }
        if (seen & field) {
            return false;
        }
        seen |= field;
    }
    if ((seen & (NAME | DHCP | IP | MASK | GATEWAY)) != (NAME | DHCP | IP | MASK | GATEWAY)) return false;
    if (seen & MODE) {
        if ((mode == 1) != (config->dhcp != 0)) return false;
        config->auto_mode = mode >= 2 ? mode - 1 : 0;
    }
    return starter_config_valid(config);
}

static bool parse_ports(char *body, struct odn_port_config *ports)
{
    memcpy(ports, starter_port_settings, sizeof starter_port_settings);
    unsigned seen = 0;
    while (*body) {
        char *part = body, *end = strchr(part, '&');
        if (end) { *end = '\0'; body = end + 1; }
        else body = part + strlen(part);
        if (part[0] != 'p' || (part[1] != '0' && part[1] != '1') ||
            !part[2] || part[3] != '=') return false;
        unsigned port = (unsigned)(part[1] - '0'), field;
        switch (part[2]) {
        case 'p': field = 0; break; case 'u': field = 1; break;
        case 'm': field = 2; break; case 'l': field = 3; break;
        case 't': field = 4; break; case 's': field = 5; break;
        case 'd': field = 6; break; case 'a': field = 7; break;
        case 'c': field = 8; break; case 'r': field = 9; break; default: return false;
        }
        unsigned bit = 1u << (port * 10 + field);
        if (seen & bit) return false;
        seen |= bit;
        const char *value = part + 4;
        if (!*value) return false;
        struct odn_port_config *p = &ports[port];
        if (field == 7) {
            if (!ipv4_parse(value, &p->input_destination)) return false;
            continue;
        }
        uint32_t n = 0;
        for (; *value; ++value) {
            if (*value < '0' || *value > '9' || n > (UINT32_MAX - (*value - '0')) / 10) return false;
            n = n * 10 + (*value - '0');
        }
        switch (field) {
        case 0:
            if (n > 2) return false;
            p->enabled = n != 0; p->protocol = n == 2 ? ODN_PORT_SACN : ODN_PORT_ARTNET; break;
        case 1: if (n > UINT16_MAX) return false; p->universe = (uint16_t)n; break;
        case 2: if (n > 1) return false; p->merge = (enum odn_port_merge)n; break;
        case 3: if (n > ODN_PORT_SCENE) return false; p->loss = (enum odn_port_loss)n; break;
        case 4: p->loss_timeout_ms = n; break;
        case 5: if (n > ODN_SWITCH_LOCK) return false; p->switch_action = (enum odn_switch_action)n; break;
        case 6: if (n > 1) return false; p->direction = (enum odn_port_direction)n; break;
        case 8: if (n > UINT16_MAX) return false; p->slots = (uint16_t)n; break;
        case 9: p->refresh_us = n; break;
        }
    }
    return seen == 0xfffff && starter_port_settings_valid(ports);
}

/* Route/direction changes are stopped and restarted asynchronously by the
 * direction manager; other changes are applied while output is paused. */
static bool ports_apply_live(const struct odn_port_config *ports)
{
    enum starter_lighting_protocol routes[STARTER_PORT_COUNT];
    uint16_t universe;
    unsigned changed_routes = 0;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        const struct odn_port_config *old = &starter_port_settings[i], *next = &ports[i];
        if (!starter_port_get(i, &routes[i], &universe)) return false;
        if (old->enabled != next->enabled || old->protocol != next->protocol ||
            old->direction != next->direction || old->universe != next->universe ||
            old->input_destination != next->input_destination ||
            (old->switch_action != next->switch_action &&
             (old->switch_action == ODN_SWITCH_INPUT || old->switch_action == ODN_SWITCH_OUTPUT ||
              next->switch_action == ODN_SWITCH_INPUT || next->switch_action == ODN_SWITCH_OUTPUT)))
            changed_routes |= 1u << i;
    }
    if (!starter_input_reconfigure(changed_routes)) return false;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        if (!(changed_routes & (1u << i)) && routes[i] != STARTER_PORT_DISABLED &&
            !starter_artnet_merge_set(i, ports[i].merge == ODN_PORT_LTP ? STARTER_ARTNET_LTP : STARTER_ARTNET_HTP)) return false;
        if (!starter_lighting_format_set(i, ports[i].slots, ports[i].refresh_us) ||
            !starter_lighting_loss_set(i, ports[i].loss, ports[i].loss_timeout_ms)) return false;
        if (!(changed_routes & (1u << i))) starter_input_set_timeout(i, ports[i].loss_timeout_ms);
    }
    memcpy(starter_port_settings, ports, sizeof starter_port_settings);
    return true;
}

static bool write_upload_block(void)
{
    if (post.buffered == 0) {
        return true;
    }
    const uint32_t address = ODN_STAGE_BASE + post.written;
    if (post.written % ODN_FLASH_PAGE == 0 && !odn_flash_erase(address)) {
        return false;
    }
    const size_t aligned = (post.buffered + 1) & ~(size_t)1;
    if (aligned != post.buffered) {
        post.block[post.buffered] = UINT8_MAX;
    }
    if (!odn_flash_write(address, post.block, aligned)) {
        return false;
    }
    post.written += post.buffered;
    post.buffered = 0;
    return true;
}

static bool buffer_upload(const uint8_t *data, size_t size)
{
    size_t position = post.received;
    if (position < sizeof(post.image)) {
        const size_t needed = sizeof(post.image) - position;
        const size_t take = size < needed ? size : needed;
        memcpy((uint8_t *)&post.image + position, data, take);
        position += take;
        data += take;
        size -= take;
        if (position == sizeof(post.image) &&
            (!odn_image_header_valid(&post.image) || post.image.size != post.expected - sizeof(post.image) ||
             !odn_flash_erase(ODN_STAGE_RECORD))) {
            return false;
        }
    }
    while (size) {
        const size_t free = sizeof(post.block) - post.buffered;
        const size_t take = size < free ? size : free;
        memcpy(post.block + post.buffered, data, take);
        post.buffered += take;
        data += take;
        size -= take;
        if (post.buffered == sizeof(post.block) && !write_upload_block()) {
            return false;
        }
    }
    return true;
}

static bool commit_upload(void)
{
    const uint16_t commit = ODN_COMMITTED;
    return write_upload_block() && post.written == post.image.size &&
           odn_vectors_valid(ODN_STAGE_BASE, post.image.size) &&
           odn_crc32((const void *)ODN_STAGE_BASE, post.image.size) == post.image.crc &&
           odn_flash_write(ODN_STAGE_RECORD, &post.image, sizeof(post.image)) &&
           odn_flash_write(ODN_STAGE_RECORD + sizeof(post.image), &commit, sizeof(commit));
}

static bool has_request_header(const char *headers, size_t size)
{
    const char marker[] = "\r\nx-opendmx-request: 1";
    for (size_t i = 0; i + sizeof(marker) <= size; ++i) {
        size_t j = 0;
        for (; j < sizeof(marker) - 1; ++j) {
            char c = headers[i + j];
            if (c >= 'A' && c <= 'Z') {
                c += 'a' - 'A';
            }
            if (c != marker[j]) {
                break;
            }
        }
        if (j == sizeof(marker) - 1 && (headers[i + j] == '\r' || headers[i + j] == '\0')) {
            return true;
        }
    }
    return false;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static bool authorized(const char *headers, size_t size)
{
    if (!starter_security.enabled) return true;
    const char name[] = "\r\nx-opendmx-key:";
    uint8_t key[ODN_SECURITY_KEY_SIZE] = {0};
    bool found = false, valid = true;
    for (size_t i = 0; i + sizeof name - 1 < size; ++i) {
        size_t j = 0;
        for (; j < sizeof name - 1; ++j) {
            char c = headers[i + j];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (c != name[j]) break;
        }
        if (j != sizeof name - 1) continue;
        if (found) { valid = false; break; }
        found = true;
        size_t start = i + j;
        while (start < size && (headers[start] == ' ' || headers[start] == '\t')) ++start;
        if (start + ODN_SECURITY_KEY_SIZE * 2 >= size) { valid = false; break; }
        for (unsigned n = 0; n < ODN_SECURITY_KEY_SIZE; ++n) {
            int hi = hex_digit(headers[start + n * 2]), lo = hex_digit(headers[start + n * 2 + 1]);
            if (hi < 0 || lo < 0) { valid = false; break; }
            key[n] = (uint8_t)((hi << 4) | lo);
        }
        char end = headers[start + ODN_SECURITY_KEY_SIZE * 2];
        if (end != '\r' && end != '\n' && end != '\0') valid = false;
    }
    bool result = found && valid && odn_security_check(&starter_security, key);
    mbedtls_platform_zeroize(key, sizeof key);
    return result;
}

err_t httpd_post_begin(void *connection, const char *uri, const char *headers, u16_t header_size,
                       int content_len, char *response, u16_t response_size, u8_t *auto_window)
{
    (void)auto_window;
    snprintf(response, response_size, "/api/error.json");
    if (post.connection || starter_reset_pending() || odn_network_change_pending() || starter_switch_locked() || !has_request_header(headers, header_size) ||
        !authorized(headers, header_size)) {
        return ERR_ARG;
    }
    enum request_kind kind;
    if (strcmp(uri, "/api/config") == 0 && content_len > 0 && content_len <= FORM_LIMIT) {
        kind = REQUEST_CONFIG;
    } else if (strcmp(uri, "/api/ports") == 0 && content_len > 0 && content_len <= FORM_LIMIT) {
        kind = REQUEST_PORTS;
    } else if (strcmp(uri, "/api/firmware") == 0 && content_len > (int)sizeof(struct odn_image) &&
               content_len <= (int)(sizeof(struct odn_image) + ODN_APP_CAPACITY)) {
        kind = REQUEST_UPDATE;
    } else if (strcmp(uri, "/api/reboot") == 0 && content_len == 0) {
        kind = REQUEST_REBOOT;
    } else if (strcmp(uri, "/api/scene0") == 0 && content_len == 512) {
        kind = REQUEST_SCENE0;
    } else if (strcmp(uri, "/api/scene1") == 0 && content_len == 512) {
        kind = REQUEST_SCENE1;
    } else if (strcmp(uri, "/api/capture0") == 0 && content_len == 0) {
        kind = REQUEST_CAPTURE0;
    } else if (strcmp(uri, "/api/capture1") == 0 && content_len == 0) {
        kind = REQUEST_CAPTURE1;
    } else if (strcmp(uri, "/api/security") == 0 &&
               (content_len == 1 || content_len == 1 + ODN_SECURITY_SALT_SIZE + ODN_SECURITY_KEY_SIZE)) {
        kind = REQUEST_SECURITY;
    } else if (strcmp(uri, "/api/auth-check") == 0 && content_len == 0) {
        kind = REQUEST_AUTH_CHECK;
    } else if (strcmp(uri, "/api/identify") == 0 && content_len == 1) {
        kind = REQUEST_IDENTIFY;
    } else {
        return ERR_ARG;
    }
    if (kind != REQUEST_REBOOT && kind != REQUEST_AUTH_CHECK && kind != REQUEST_IDENTIFY) {
        starter_lighting_flash_begin();
        starter_input_flash_begin();
    }
    memset(&post, 0, sizeof(post));
    post.connection = connection;
    post.kind = kind;
    post.expected = content_len;
    return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *packet)
{
    bool ok = connection == post.connection && !post.failed &&
              packet->tot_len <= post.expected - post.received;
    for (const struct pbuf *p = packet; ok && p; p = p->next) {
        if (post.kind == REQUEST_UPDATE) {
            ok = buffer_upload(p->payload, p->len);
        } else if (post.kind == REQUEST_SCENE0 || post.kind == REQUEST_SCENE1 || post.kind == REQUEST_SECURITY) {
            memcpy(post.block + post.received, p->payload, p->len);
        } else {
            memcpy(post.form + post.received, p->payload, p->len);
        }
        if (ok) {
            post.received += p->len;
        }
    }
    pbuf_free(packet);
    if (!ok && connection == post.connection) {
        post.failed = true;
    }
    return ok ? ERR_OK : ERR_VAL;
}

void httpd_post_finished(void *connection, char *response, u16_t response_size)
{
    bool ok = false, unavailable = false, live_applied = false, network_change = false;
    if (connection == post.connection) {
        if (!post.failed && post.received == post.expected) {
            switch (post.kind) {
            case REQUEST_CONFIG: {
                struct node_config config = { .legacy_artpoll = starter_config.legacy_artpoll };
                bool valid = memchr(post.form, '\0', post.received) == NULL && parse_config(post.form, &config);
                bool same_network = valid && config.dhcp == starter_config.dhcp &&
                    (config.dhcp || (config.auto_mode == starter_config.auto_mode &&
                     (config.auto_mode || (config.ip == starter_config.ip && config.mask == starter_config.mask &&
                                           config.gateway == starter_config.gateway))));
                bool static_change = valid && !config.dhcp && !starter_config.dhcp && !same_network;
                ok = valid && starter_config_save(&config);
                if (ok && static_change && netif_default && netif_default->hwaddr_len == 6) {
                    uint32_t ip = config.ip, mask = config.mask, gateway = config.gateway;
                    if (config.auto_mode) {
                        ip = odn_artnet_automatic_address(netif_default->hwaddr, ODN_ARTNET_OEM_CODE,
                                                          config.auto_mode == 1 ? 2 : 10);
                        mask = UINT32_C(0xff000000); gateway = 0;
                    }
                    network_change = odn_network_change_schedule(netif_default, ip, mask, gateway, sys_now());
                }
                if (ok && (same_network || network_change)) {
                    starter_config = config;
                    odn_artnet_discovery_set_broadcast(config.legacy_artpoll != 0);
                    starter_input_set_name(starter_config.name);
                    live_applied = true;
                }
                break;
            }
            case REQUEST_PORTS: {
                struct odn_port_config ports[STARTER_PORT_COUNT];
                bool valid = memchr(post.form, '\0', post.received) == NULL && parse_ports(post.form, ports);
                ok = valid && starter_port_settings_save(ports);
                if (ok) live_applied = ports_apply_live(ports);
                break;
            }
            case REQUEST_UPDATE:
                ok = commit_upload();
                break;
            case REQUEST_REBOOT:
                ok = true;
                break;
            case REQUEST_SCENE0: case REQUEST_SCENE1: {
                unsigned port = post.kind == REQUEST_SCENE0 ? 0 : 1;
                ok = starter_scene_save(port, post.block);
                if (ok) starter_lighting_scene_changed(port);
                break;
            }
            case REQUEST_CAPTURE0: case REQUEST_CAPTURE1: {
                unsigned port = post.kind == REQUEST_CAPTURE0 ? 0 : 1;
                enum starter_lighting_protocol protocol;
                uint16_t universe;
                bool captured = starter_input_active(port) ? starter_input_snapshot(port, post.block) :
                    starter_port_get(port, &protocol, &universe) && protocol != STARTER_PORT_DISABLED &&
                    starter_lighting_snapshot(port, post.block);
                if (captured) {
                    ok = starter_scene_save(port, post.block);
                    if (ok) starter_lighting_scene_changed(port);
                } else unavailable = true;
                break;
            }
            case REQUEST_SECURITY: {
                struct odn_security_config next = {0};
                if (post.expected == 1 && post.block[0] == 0) ok = starter_security_save(&next);
                else if (post.expected == 1 + ODN_SECURITY_SALT_SIZE + ODN_SECURITY_KEY_SIZE && post.block[0] == 1 &&
                         odn_security_create(&next, post.block + 1, post.block + 1 + ODN_SECURITY_SALT_SIZE))
                    ok = starter_security_save(&next);
                mbedtls_platform_zeroize(&next, sizeof next);
                break;
            }
            case REQUEST_AUTH_CHECK:
                ok = true;
                break;
            case REQUEST_IDENTIFY:
                if (post.form[0] == '0' || post.form[0] == '1') {
                    starter_identify_set(post.form[0] == '1');
                    ok = true;
                }
                break;
            }
        }
        if (post.kind == REQUEST_SECURITY) mbedtls_platform_zeroize(post.block, sizeof post.block);
        if (post.kind != REQUEST_REBOOT && post.kind != REQUEST_AUTH_CHECK && post.kind != REQUEST_IDENTIFY) {
            starter_input_flash_end();
            starter_lighting_flash_end();
        }
        post.connection = NULL;
    }
    if (ok && post.kind == REQUEST_AUTH_CHECK) {
        snprintf(response, response_size, "/api/auth-ok.json");
        return;
    }
    if (ok && post.kind == REQUEST_IDENTIFY) {
        snprintf(response, response_size, "/api/identify-saved.json");
        return;
    }
    bool scene_saved = post.kind == REQUEST_SCENE0 || post.kind == REQUEST_SCENE1 ||
                       post.kind == REQUEST_CAPTURE0 || post.kind == REQUEST_CAPTURE1;
    bool security_saved = post.kind == REQUEST_SECURITY;
    if (ok && !scene_saved && !security_saved && !live_applied) starter_schedule_reset(sys_now());
    snprintf(response, response_size, ok ? (scene_saved ? "/api/saved.json" :
             security_saved ? "/api/security-saved.json" : live_applied ?
             (post.kind == REQUEST_PORTS ? "/api/ports-saved.json" : network_change ? "/api/network-saved.json" : "/api/config-saved.json") : "/api/ok.json") :
             unavailable ? "/api/scene-unavailable.json" : "/api/error.json");
}

static void format_ip(char text[16], uint32_t ip)
{
    snprintf(text, 16, "%u.%u.%u.%u", (unsigned)(ip >> 24), (unsigned)((ip >> 16) & 255),
             (unsigned)((ip >> 8) & 255), (unsigned)(ip & 255));
}

static int json_file(struct fs_file *file, const char *body, bool success)
{
    const char *status = success ? "200 OK" : "400 Bad Request";
    const size_t length = strlen(body);
    const size_t capacity = length + 160;
    char *data = mem_malloc(capacity);
    if (!data) {
        return 0;
    }
    const int written = snprintf(data, capacity,
        "HTTP/1.0 %s\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"
        "Connection: close\r\nContent-Length: %u\r\n\r\n%s", status, (unsigned)length, body);
    if (written < 0 || (size_t)written >= capacity) {
        mem_free(data);
        return 0;
    }
    *file = (struct fs_file){.data = data, .len = written, .index = written,
                            .pextension = data, .flags = FS_FILE_FLAGS_HEADER_INCLUDED};
    return 1;
}

int fs_open_custom(struct fs_file *file, const char *name)
{
#ifdef ODN_DEBUG
    if (strcmp(name, "/api/debug.json") == 0) {
        struct odn_rx_debug_stats rx0 = {0}, rx1 = {0};
        bool active0 = odn_stm32_rx_get_debug(0, &rx0);
        bool active1 = odn_stm32_rx_get_debug(1, &rx1);
        const struct stats_mem *pool = lwip_stats.memp[MEMP_PBUF_POOL];
        if (!pool) return 0;
        char body[640];
        int length = snprintf(body, sizeof body,
            "{\"pbuf_used\":%lu,\"pbuf_peak\":%lu,\"pbuf_errors\":%lu,"
            "\"rx_descriptors_sampled_peak\":%lu,\"tx_descriptors_sampled_peak\":%lu,"
            "\"inputs\":[{\"active\":%s,\"queue_peak\":%u,\"raw_noise\":%lu,\"raw_overrun\":%lu,\"raw_framing\":%lu,\"deferred_framing\":%lu},"
            "{\"active\":%s,\"queue_peak\":%u,\"raw_noise\":%lu,\"raw_overrun\":%lu,\"raw_framing\":%lu,\"deferred_framing\":%lu}]}",
            (unsigned long)pool->used, (unsigned long)pool->max, (unsigned long)pool->err,
            (unsigned long)odn_debug_report.rx_descriptor_peak, (unsigned long)odn_debug_report.tx_descriptor_peak,
            active0 ? "true" : "false", (unsigned)rx0.queue_peak, (unsigned long)rx0.raw_noise,
            (unsigned long)rx0.raw_overrun, (unsigned long)rx0.raw_framing, (unsigned long)rx0.deferred_framing,
            active1 ? "true" : "false", (unsigned)rx1.queue_peak, (unsigned long)rx1.raw_noise,
            (unsigned long)rx1.raw_overrun, (unsigned long)rx1.raw_framing, (unsigned long)rx1.deferred_framing);
        return length >= 0 && (size_t)length < sizeof body ? json_file(file, body, true) : 0;
    }
#endif
    if (!strcmp(name, "/api/scene0.bin") || !strcmp(name, "/api/scene1.bin")) {
        static const char header[] = "HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\n"
            "Cache-Control: no-store\r\nConnection: close\r\nContent-Length: 512\r\n\r\n";
        size_t length = sizeof header - 1 + 512;
        char *data = mem_malloc(length);
        if (!data) return 0;
        unsigned port = name[10] == '0' ? 0 : 1;
        memcpy(data, header, sizeof header - 1);
        const uint8_t *levels = starter_scene_levels(port);
        if (levels) memcpy(data + sizeof header - 1, levels, 512);
        else memset(data + sizeof header - 1, 0, 512);
        *file = (struct fs_file){.data = data, .len = (int)length, .index = (int)length,
            .pextension = data, .flags = FS_FILE_FLAGS_HEADER_INCLUDED};
        return 1;
    }
    if (strcmp(name, "/api/identify.json") == 0)
        return json_file(file, starter_identify_active() ? "{\"active\":true}" : "{\"active\":false}", true);
    if (strcmp(name, "/api/identify-saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"message\":\"Identification light updated.\"}", true);
    if (strcmp(name, "/api/ok.json") == 0) {
        return json_file(file, "{\"ok\":true,\"message\":\"Accepted. The node is restarting.\"}", true);
    }
    if (strcmp(name, "/api/saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"message\":\"Scene saved.\"}", true);
    if (strcmp(name, "/api/ports-saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"message\":\"Port settings saved; applying changes.\"}", true);
    if (strcmp(name, "/api/network-saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"reconnect\":true,\"message\":\"Network settings saved; reconnect at the new address.\"}", true);
    if (strcmp(name, "/api/config-saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"message\":\"Device name saved.\"}", true);
    if (strcmp(name, "/api/security-saved.json") == 0)
        return json_file(file, "{\"ok\":true,\"restart\":false,\"message\":\"Password settings saved.\"}", true);
    if (strcmp(name, "/api/auth-ok.json") == 0)
        return json_file(file, "{\"ok\":true,\"message\":\"Unlocked for this browser tab.\"}", true);
    if (strcmp(name, "/api/security.json") == 0) {
        static const char hex[] = "0123456789abcdef";
        char salt[ODN_SECURITY_SALT_SIZE * 2 + 1];
        for (unsigned i = 0; i < ODN_SECURITY_SALT_SIZE; ++i) {
            salt[i*2] = hex[starter_security.salt[i] >> 4]; salt[i*2+1] = hex[starter_security.salt[i] & 15];
        }
        salt[sizeof salt - 1] = '\0';
        char body[160];
        int length = snprintf(body, sizeof body, "{\"enabled\":%s,\"salt\":\"%s\",\"iterations\":%u,\"scheme\":%u}",
            starter_security.enabled ? "true" : "false", salt, ODN_SECURITY_ITERATIONS,
            starter_security.enabled ? starter_security.scheme : ODN_SECURITY_SCHEME);
        return length >= 0 && (size_t)length < sizeof body ? json_file(file, body, true) : 0;
    }
    if (strcmp(name, "/api/scene-unavailable.json") == 0)
        return json_file(file, "{\"ok\":false,\"message\":\"No source levels to capture. Enable the port and send DMX or network data first.\"}", false);
    if (strcmp(name, "/api/error.json") == 0) {
        return json_file(file, "{\"ok\":false,\"message\":\"Request rejected. Check the settings or firmware file.\"}", false);
    }
    if (strcmp(name, "/api/config.json") == 0) {
        const struct node_config *config = &starter_config;
        char ip[16], mask[16], gateway[16], current[16], auto2[16], auto10[16];
        format_ip(ip, config->ip);
        format_ip(mask, config->mask);
        format_ip(gateway, config->gateway);
        const struct netif *netif = netif_default;
        uint8_t zero_mac[6] = {0};
        const uint8_t *mac = netif && netif->hwaddr_len == 6 ? netif->hwaddr : zero_mac;
        format_ip(current, netif ? lwip_ntohl(ip4_addr_get_u32(netif_ip4_addr(netif))) : 0);
        format_ip(auto2, odn_artnet_automatic_address(mac, ODN_ARTNET_OEM_CODE, 2));
        format_ip(auto10, odn_artnet_automatic_address(mac, ODN_ARTNET_OEM_CODE, 10));
        char body[384];
        const int length = snprintf(body, sizeof(body),
            "{\"board\":\"%s\",\"version\":\"%s\",\"name\":\"%s\",\"dhcp\":%u,\"mode\":%u,"
            "\"ip\":\"%s\",\"mask\":\"%s\",\"gateway\":\"%s\","
            "\"current_ip\":\"%s\",\"auto2_ip\":\"%s\",\"auto10_ip\":\"%s\",\"artpoll\":%u}",
            BOARD_NAME, ODN_STARTER_VERSION, config->name, config->dhcp,
            config->auto_mode ? (unsigned)config->auto_mode + 1 : config->dhcp ? 1u : 0u,
            ip, mask, gateway, current, auto2, auto10, (unsigned)config->legacy_artpoll);
        return length >= 0 && (size_t)length < sizeof(body) ? json_file(file, body, true) : 0;
    }
    if (strcmp(name, "/api/ports.json") == 0) {
        enum starter_lighting_protocol p0, p1;
        uint16_t u0, u1;
        if (!starter_port_get(0, &p0, &u0) || !starter_port_get(1, &p1, &u1))
            return json_file(file, "{\"ready\":false,\"ports\":[]}", true);
        const struct odn_port_config *a = &starter_port_settings[0], *b = &starter_port_settings[1];
        char body[896], dest0[16], dest1[16];
        format_ip(dest0, a->input_destination); format_ip(dest1, b->input_destination);
        int length = snprintf(body, sizeof body,
            "{\"ready\":true,\"locked\":%s,\"ports\":[{\"protocol\":%u,\"universe\":%u,\"switch_active\":%s},"
            "{\"protocol\":%u,\"universe\":%u,\"switch_active\":%s}],"
            "\"input_active\":[%s,%s],\"applying\":[%s,%s],"
            "\"settings\":[{\"protocol\":%u,\"universe\":%u,\"merge\":%u,\"loss\":%u,\"timeout\":%lu,\"switch_action\":%u,\"direction\":%u,\"input_destination\":\"%s\",\"slots\":%u,\"refresh_us\":%lu},"
            "{\"protocol\":%u,\"universe\":%u,\"merge\":%u,\"loss\":%u,\"timeout\":%lu,\"switch_action\":%u,\"direction\":%u,\"input_destination\":\"%s\",\"slots\":%u,\"refresh_us\":%lu}]}",
            starter_switch_locked() ? "true" : "false",
            (unsigned)p0, (unsigned)u0, starter_switch_active(0) ? "true" : "false",
            (unsigned)p1, (unsigned)u1, starter_switch_active(1) ? "true" : "false",
            starter_input_active(0) ? "true" : "false", starter_input_active(1) ? "true" : "false",
            starter_input_reconfigure_pending(0) ? "true" : "false", starter_input_reconfigure_pending(1) ? "true" : "false",
            a->enabled ? (unsigned)a->protocol + 1 : 0, (unsigned)a->universe,
            (unsigned)a->merge, (unsigned)a->loss, (unsigned long)a->loss_timeout_ms, (unsigned)a->switch_action, (unsigned)a->direction, dest0, (unsigned)a->slots, (unsigned long)a->refresh_us,
            b->enabled ? (unsigned)b->protocol + 1 : 0, (unsigned)b->universe,
            (unsigned)b->merge, (unsigned)b->loss, (unsigned long)b->loss_timeout_ms, (unsigned)b->switch_action, (unsigned)b->direction, dest1, (unsigned)b->slots, (unsigned long)b->refresh_us);
        return length >= 0 && (size_t)length < sizeof body ? json_file(file, body, true) : 0;
    }
    if (strcmp(name, "/api/diagnostics.json") == 0) {
        const uint32_t now = sys_now();
        const uint32_t speed = (odn_diagnostics.phy_special_status >> 2) & 7;
        struct starter_input_stats input0 = {0}, input1 = {0};
        (void)starter_input_get_stats(0, &input0); (void)starter_input_get_stats(1, &input1);
        struct odn_heap_state c_heap = odn_c_heap_stats();
        char body[1024];
        int length = snprintf(body, sizeof body,
            "{\"uptime_ms\":%lu,\"reset_flags\":%lu,\"watchdog_enabled\":%s,\"sampled_ram_gap\":%lu,"
            "\"lwip_heap_used\":%lu,\"lwip_heap_peak\":%lu,\"lwip_heap_errors\":%lu,"
            "\"c_heap_committed\":%lu,\"c_heap_peak\":%lu,\"c_heap_limit\":%lu,\"c_heap_failures\":%lu,\"link\":%s,\"speed_mbps\":%u,"
            "\"rx_frames\":%lu,\"tx_frames\":%lu,\"rx_dropped\":%lu,\"tx_busy\":%lu,"
            "\"phy_symbol_valid\":%s,\"phy_symbol_errors\":%lu,"
            "\"artnet_packets\":%lu,\"artnet_rejected\":%lu,\"sacn_packets\":%lu,\"sacn_rejected\":%lu,"
            "\"missed_refreshes\":[%lu,%lu],"
            "\"inputs\":[{\"frames\":%lu,\"invalid\":%lu,\"uart_errors\":%lu,\"overflows\":%lu,\"forwarded\":%lu,\"send_failures\":%lu,\"send_failures_offline\":%lu},"
            "{\"frames\":%lu,\"invalid\":%lu,\"uart_errors\":%lu,\"overflows\":%lu,\"forwarded\":%lu,\"send_failures\":%lu,\"send_failures_offline\":%lu}]}",
            (unsigned long)odn_diagnostics.uptime_ms, (unsigned long)odn_diagnostics.reset_flags,
            odn_diagnostics.watchdog_enabled ? "true" : "false", (unsigned long)odn_diagnostics.sampled_ram_gap,
            (unsigned long)lwip_stats.mem.used, (unsigned long)lwip_stats.mem.max, (unsigned long)lwip_stats.mem.err,
            (unsigned long)c_heap.used, (unsigned long)c_heap.peak, (unsigned long)odn_c_heap_capacity(), (unsigned long)c_heap.failures,
            (odn_diagnostics.phy_basic_status & 4) ? "true" : "false",
            speed == 2 || speed == 6 ? 100u : speed == 1 || speed == 5 ? 10u : 0u,
            (unsigned long)odn_diagnostics.rx_frames, (unsigned long)odn_diagnostics.tx_frames,
            (unsigned long)odn_diagnostics.rx_dropped, (unsigned long)odn_diagnostics.tx_busy,
            odn_diagnostics.phy_symbol_valid ? "true" : "false", (unsigned long)odn_diagnostics.phy_symbol_errors,
            (unsigned long)odn_artnet_stats.dmx_packets, (unsigned long)odn_artnet_stats.rejected_packets,
            (unsigned long)odn_sacn_stats.packets, (unsigned long)odn_sacn_stats.rejected,
            (unsigned long)starter_lighting_missed(0, now), (unsigned long)starter_lighting_missed(1, now),
            (unsigned long)input0.frames, (unsigned long)input0.invalid, (unsigned long)input0.uart_errors, (unsigned long)input0.overflows,
            (unsigned long)input0.forwarded, (unsigned long)input0.send_failures, (unsigned long)input0.send_failures_offline,
            (unsigned long)input1.frames, (unsigned long)input1.invalid, (unsigned long)input1.uart_errors, (unsigned long)input1.overflows,
            (unsigned long)input1.forwarded, (unsigned long)input1.send_failures, (unsigned long)input1.send_failures_offline);
        return length >= 0 && (size_t)length < sizeof body ? json_file(file, body, true) : 0;
    }
    return 0;
}

void fs_close_custom(struct fs_file *file)
{
    mem_free(file->pextension);
}
