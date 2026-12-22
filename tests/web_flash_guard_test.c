#include "starter.h"
#include "odn_flash.h"
#include "sacn_router.h"
#include "artnet_router.h"
#include "input.h"
#include <lwip/apps/httpd.h>
#include <lwip/pbuf.h>
#include <lwip/netif.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <lwip/apps/fs.h>
#include <lwip/mem.h>
#include <lwip/stats.h>
#include "diagnostics.h"
#include "c_heap.h"
#ifdef ODN_DEBUG
#include "stm32_rx.h"
volatile struct odn_debug_report odn_debug_report;
bool odn_stm32_rx_get_debug(unsigned port, struct odn_rx_debug_stats *out)
{ if (port != 0) return false; *out = (struct odn_rx_debug_stats){1, 2, 3, 4, 17}; return true; }
#endif
#include "artnet_udp.h"
#include "sacn_udp.h"
#include <string.h>
static unsigned begins, ends, saves, resets, scene_updates;
static bool scenes_available = true;
static bool broadcast_discovery;
void odn_artnet_discovery_set_broadcast(bool enabled) { broadcast_discovery = enabled; }
static bool identify_active;
void starter_identify_set(bool enabled) { identify_active = enabled; }
bool starter_identify_active(void) { return identify_active; }
struct stats_ lwip_stats;
volatile struct odn_diagnostics odn_diagnostics;
volatile struct odn_artnet_udp_stats odn_artnet_stats;
volatile struct odn_sacn_udp_stats odn_sacn_stats;
void *mem_malloc(mem_size_t n) { return malloc(n); }
void mem_free(void *p) { free(p); }
u32_t lwip_htonl(u32_t value)
{
#if BYTE_ORDER == LITTLE_ENDIAN
    return __builtin_bswap32(value);
#else
    return value;
#endif
}
bool starter_switch_active(unsigned port) { (void)port; return false; }
uint32_t starter_lighting_missed(unsigned port, uint32_t now) { (void)port; (void)now; return 0; }
struct odn_heap_state odn_c_heap_stats(void) { return (struct odn_heap_state){0}; }
size_t odn_c_heap_capacity(void) { return 0; }
int fs_open_custom(struct fs_file *, const char *);
void fs_close_custom(struct fs_file *);
static bool network_change_pending;
uint32_t odn_artnet_automatic_address(const uint8_t mac[6], uint16_t oem, uint8_t prefix)
{ (void)mac; (void)oem; return (uint32_t)prefix << 24; }
static struct netif test_netif = {.hwaddr_len = 6, .hwaddr = {2, 1, 2, 3, 4, 5}};
struct netif *netif_default = &test_netif;
bool odn_network_change_pending(void) { return network_change_pending; }
bool odn_network_change_schedule(struct netif *n, uint32_t ip, uint32_t mask, uint32_t gateway, uint32_t now)
{ (void)ip; (void)mask; (void)gateway; (void)now; assert(n == &test_netif); network_change_pending = true; return true; }
static bool switch_locked;
bool starter_switch_locked(void) { return switch_locked; }
static bool input_mode, snapshot_available;
static unsigned name_updates, reconfigure_mask;
static bool can_reconfigure = true;
bool starter_input_reconfigure(unsigned mask) { reconfigure_mask |= mask; return can_reconfigure; }
bool starter_input_reconfigure_pending(unsigned port) { return (reconfigure_mask & (1u << port)) != 0; }
void starter_input_set_name(const char *name) { assert(name && *name); ++name_updates; }
void starter_input_set_timeout(unsigned port, uint32_t timeout) { assert(port < 2 && timeout >= 100); }
bool starter_artnet_merge_set(unsigned port, enum starter_artnet_merge mode) { (void)mode; return port < 2; }
bool starter_lighting_loss_set(unsigned port, enum odn_port_loss mode, uint32_t timeout) { (void)mode; return port < 2 && timeout >= 100; }
bool starter_lighting_format_set(unsigned port, uint16_t slots, uint32_t refresh) { return port < 2 && slots && refresh >= 25000; }
bool starter_input_active(unsigned port) { (void)port; return input_mode; }
bool starter_input_snapshot(unsigned port, uint8_t levels[512])
{ (void)port; if (!snapshot_available) return false; memset(levels, 0, 512); levels[0] = 91; return true; }
bool starter_lighting_snapshot(unsigned port, uint8_t levels[512])
{ (void)port; if (!snapshot_available) return false; memset(levels, 0, 512); levels[0] = 42; return true; }
bool starter_input_get_stats(unsigned port, struct starter_input_stats *stats) { (void)port; (void)stats; return false; }
void starter_input_flash_begin(void) {}
void starter_input_flash_end(void) {}
struct node_config starter_config;
struct odn_security_config starter_security;
static struct node_config last_saved_config;
struct odn_port_config starter_port_settings[STARTER_PORT_COUNT];
static uint8_t starter_scenes[STARTER_PORT_COUNT][513];
const uint8_t *starter_scene_levels(unsigned port)
{ return scenes_available && port < STARTER_PORT_COUNT ? starter_scenes[port] + 1 : NULL; }
static unsigned saved_scene_port; static uint8_t saved_scene_first;
bool starter_scene_save(unsigned port, const uint8_t levels[512])
{ saved_scene_port = port; saved_scene_first = levels[0]; ++saves; return true; }
bool starter_security_save(const struct odn_security_config *security)
{ starter_security = *security; ++saves; return true; }
static struct odn_port_config saved_ports[STARTER_PORT_COUNT];
bool starter_port_settings_valid(const struct odn_port_config *p)
{ return p[0].loss_timeout_ms >= 100 && p[1].loss_timeout_ms >= 100 && p[0].universe <= 32767; }
bool starter_port_settings_save(const struct odn_port_config *p)
{ memcpy(saved_ports, p, sizeof saved_ports); ++saves; return true; }
bool starter_port_get(unsigned port, enum starter_lighting_protocol *protocol, uint16_t *universe)
{ if (port > 1) return false; *protocol = port ? STARTER_PORT_SACN : STARTER_PORT_ARTNET; *universe = port; return true; }
void starter_lighting_flash_begin(void) { ++begins; }
void starter_lighting_flash_end(void) { ++ends; }
void starter_lighting_scene_changed(unsigned port) { assert(port < 2); ++scene_updates; }
bool starter_reset_pending(void) { return false; }
void starter_schedule_reset(uint32_t now) { (void)now; ++resets; }
bool starter_config_valid(const struct node_config *c) { (void)c; return true; }
bool starter_config_save(const struct node_config *c) { last_saved_config = *c; ++saves; return true; }
u32_t sys_now(void) { return 0; }
u8_t pbuf_free(struct pbuf *p) { (void)p; return 1; }
bool odn_flash_erase(uint32_t a) { (void)a; return true; }
bool odn_flash_write(uint32_t a, const void *p, size_t n) { (void)a; (void)p; (void)n; return true; }
bool odn_image_header_valid(const struct odn_image *p) { (void)p; return false; }
bool odn_vectors_valid(uint32_t a, uint32_t n) { (void)a; (void)n; return false; }
uint32_t odn_crc32(const void *p, size_t n) { (void)p; (void)n; return 0; }
static const char headers[] = "\r\nX-OpenDMX-Request: 1\r\n";
int main(void)
{
    int conn1, conn2; char response[128]; u8_t window = 1;
    struct fs_file file;
#ifdef ODN_DEBUG
    struct stats_mem pool = {0}; pool.used = 1; pool.max = 4; pool.err = 2;
    lwip_stats.memp[MEMP_PBUF_POOL] = &pool;
    odn_debug_report.rx_descriptor_peak = 3;
    assert(fs_open_custom(&file, "/api/debug.json"));
    assert(strstr(file.data, "\"pbuf_peak\":4") && strstr(file.data, "\"queue_peak\":17") &&
           strstr(file.data, "\"raw_overrun\":2") && strstr(file.data, "\"active\":false") &&
           strstr(file.data, "\"rx_descriptors_sampled_peak\":3"));
    fs_close_custom(&file);
#else
    assert(!fs_open_custom(&file, "/api/debug.json"));
#endif
    assert(fs_open_custom(&file, "/api/identify.json") && strstr(file.data, "\"active\":false"));
    fs_close_custom(&file);
    const char on[] = "1", off[] = "0", bad_identify[] = "x";
    struct pbuf identify_body = {.payload = (void *)on, .len = 1, .tot_len = 1};
    assert(httpd_post_begin(&conn1, "/api/identify", headers, sizeof headers - 1, 1, response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &identify_body) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(identify_active && !strcmp(response, "/api/identify-saved.json") && !begins && !ends && !resets);
    assert(fs_open_custom(&file, "/api/identify.json") && strstr(file.data, "\"active\":true"));
    fs_close_custom(&file);
    identify_body.payload = (void *)bad_identify;
    assert(httpd_post_begin(&conn1, "/api/identify", headers, sizeof headers - 1, 1, response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &identify_body) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(identify_active && !strcmp(response, "/api/error.json") && !begins && !ends && !resets);
    identify_body.payload = (void *)off;
    assert(httpd_post_begin(&conn1, "/api/identify", headers, sizeof headers - 1, 1, response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &identify_body) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!identify_active && !strcmp(response, "/api/identify-saved.json") && !begins && !ends && !resets);
    switch_locked = true;
    assert(httpd_post_begin(&conn1, "/api/identify", headers, sizeof headers - 1, 1, response, sizeof response, &window) != ERR_OK);
    switch_locked = false;
    starter_scenes[0][1] = 22; starter_scenes[0][512] = 66;
    assert(fs_open_custom(&file, "/api/scene0.bin"));
    assert(file.len >= 512 && (uint8_t)file.data[file.len - 512] == 22 && (uint8_t)file.data[file.len - 1] == 66);
    fs_close_custom(&file);
    starter_scenes[1][1] = 41; starter_scenes[1][512] = 93;
    assert(fs_open_custom(&file, "/api/scene1.bin"));
    assert(file.len >= 512 && (uint8_t)file.data[file.len - 512] == 41 && (uint8_t)file.data[file.len - 1] == 93);
    fs_close_custom(&file);
    scenes_available = false;
    assert(fs_open_custom(&file, "/api/scene1.bin"));
    for (int i = file.len - 512; i < file.len; ++i) assert(file.data[i] == 0);
    fs_close_custom(&file);
    scenes_available = true;
    const char form[] = "name=Node&dhcp=1&ip=0.0.0.0&mask=0.0.0.0&gateway=0.0.0.0";
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1,
                            sizeof form - 1, response, sizeof response, &window) == ERR_OK);
    assert(begins == 1 && ends == 0);
    assert(httpd_post_begin(&conn2, "/api/config", headers, sizeof headers - 1,
                            sizeof form - 1, response, sizeof response, &window) != ERR_OK);
    struct pbuf p = {.payload = (void *)form, .len = sizeof form - 1, .tot_len = sizeof form - 1};
    assert(httpd_post_receive_data(&conn1, &p) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(ends == 1 && saves == 1 && strcmp(response, "/api/ok.json") == 0);
    assert(httpd_post_begin(&conn1, "/api/firmware", headers, sizeof headers - 1,
                            sizeof(struct odn_image) + 1, response, sizeof response, &window) == ERR_OK);
    assert(begins == 2);
    httpd_post_finished(&conn1, response, sizeof response); /* disconnect/incomplete */
    assert(ends == 2 && strcmp(response, "/api/error.json") == 0);
    assert(httpd_post_begin(&conn1, "/api/firmware", headers, sizeof headers - 1,
                            sizeof(struct odn_image) + 1, response, sizeof response, &window) == ERR_OK);
    struct odn_image bad_image = {0};
    struct pbuf bad = {.payload = &bad_image, .len = sizeof bad_image, .tot_len = sizeof bad_image};
    assert(httpd_post_receive_data(&conn1, &bad) != ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(begins == 3 && ends == 3 && strcmp(response, "/api/error.json") == 0);
    assert(httpd_post_begin(&conn1, "/api/reboot", headers, sizeof headers - 1,
                            0, response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(begins == 3 && ends == 3);
    const char ports_form[] = "p0p=1&p0u=42&p0m=1&p0l=2&p0t=3000&p0s=6&p0d=0&p0a=2.1.2.3&p0c=128&p0r=50000&p1p=2&p1u=12&p1m=0&p1l=0&p1t=2500&p1s=7&p1d=1&p1a=0.0.0.0&p1c=512&p1r=25000";
    assert(httpd_post_begin(&conn1, "/api/ports", headers, sizeof headers - 1,
                            sizeof ports_form - 1, response, sizeof response, &window) == ERR_OK);
    struct pbuf pp = {.payload = (void *)ports_form, .len = sizeof ports_form - 1, .tot_len = sizeof ports_form - 1};
    assert(httpd_post_receive_data(&conn1, &pp) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/ports-saved.json") && saves == 2 && begins == 4 && ends == 4);
    assert(reconfigure_mask == 3);
    assert(saved_ports[0].enabled && saved_ports[0].universe == 42 && saved_ports[0].merge == ODN_PORT_LTP && saved_ports[0].loss == ODN_PORT_SCENE);
    assert(saved_ports[0].switch_action == ODN_SWITCH_IDENTIFY && saved_ports[1].switch_action == ODN_SWITCH_LOCK);
    assert(saved_ports[0].direction == ODN_PORT_INPUT && saved_ports[0].input_destination == 0x02010203);
    assert(saved_ports[0].slots == 128 && saved_ports[0].refresh_us == 50000);
    assert(saved_ports[1].protocol == ODN_PORT_SACN && saved_ports[1].universe == 12);
    uint8_t scene[512] = {77};
    assert(httpd_post_begin(&conn1, "/api/scene1", headers, sizeof headers - 1,
                            sizeof scene, response, sizeof response, &window) == ERR_OK);
    struct pbuf sp = {.payload = scene, .len = sizeof scene, .tot_len = sizeof scene};
    assert(httpd_post_receive_data(&conn1, &sp) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/saved.json") && saved_scene_port == 1 && saved_scene_first == 77);
    assert(resets == 2 && scene_updates == 1);
    /* Keep the earlier expected save/pause counts relative to this scene write. */
    --saves; --begins; --ends;
    /* Capture uses the active direction, rejects missing data, and saves a 512-channel snapshot. */
    assert(httpd_post_begin(&conn1, "/api/capture0", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/scene-unavailable.json"));
    snapshot_available = true;
    assert(httpd_post_begin(&conn1, "/api/capture0", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/saved.json") && saved_scene_port == 0 && saved_scene_first == 42);
    input_mode = true;
    assert(httpd_post_begin(&conn1, "/api/capture1", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/saved.json") && saved_scene_port == 1 && saved_scene_first == 91);
    assert(resets == 2 && scene_updates == 3);
    input_mode = false; saves -= 2; begins -= 3; ends -= 3;
    const char invalid[] = "p0p=1&p0u=42&p0m=1&p0l=1&p0t=3000&p0s=0&p1p=2&p1u=12&p1m=0&p1l=0&p1t=2500&p1s=0&p1t=2500";
    assert(httpd_post_begin(&conn1, "/api/ports", headers, sizeof headers - 1,
                            sizeof invalid - 1, response, sizeof response, &window) == ERR_OK);
    struct pbuf bad_port = {.payload = (void *)invalid, .len = sizeof invalid - 1, .tot_len = sizeof invalid - 1};
    assert(httpd_post_receive_data(&conn1, &bad_port) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/error.json") && saves == 2 && begins == 5 && ends == 5);
    starter_config.dhcp = 1; /* switching from DHCP still takes the restart path */
    const char automatic[] = "name=Node&dhcp=0&mode=3&ip=0.0.0.0&mask=0.0.0.0&gateway=0.0.0.0";
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1,
                            sizeof automatic - 1, response, sizeof response, &window) == ERR_OK);
    struct pbuf ap = {.payload = (void *)automatic, .len = sizeof automatic - 1, .tot_len = sizeof automatic - 1};
    assert(httpd_post_receive_data(&conn1, &ap) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/ok.json") && last_saved_config.auto_mode == 2 && !last_saved_config.dhcp);
    const char conflict[] = "name=Node&dhcp=1&mode=3&ip=0.0.0.0&mask=0.0.0.0&gateway=0.0.0.0";
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1,
                            sizeof conflict - 1, response, sizeof response, &window) == ERR_OK);
    struct pbuf cp = {.payload = (void *)conflict, .len = sizeof conflict - 1, .tot_len = sizeof conflict - 1};
    assert(httpd_post_receive_data(&conn1, &cp) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/error.json") && saves == 3);
    /* A name-only save is applied live; an address change still schedules a restart. */
    starter_config = (struct node_config){.name = "Node", .dhcp = 1, .legacy_artpoll = 1};
    const char name_only[] = "name=NewName&dhcp=1&mode=1&ip=0.0.0.0&mask=0.0.0.0&gateway=0.0.0.0";
    struct pbuf np = {.payload = (void *)name_only, .len = sizeof name_only - 1, .tot_len = sizeof name_only - 1};
    unsigned prior_resets = resets;
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1, sizeof name_only - 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &np) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/config-saved.json") && resets == prior_resets && name_updates == 1);
    assert(!strcmp(starter_config.name, "NewName") && starter_config.legacy_artpoll == 1 && broadcast_discovery);
    assert(fs_open_custom(&file, "/api/config.json") && strstr(file.data, "\"artpoll\":1"));
    fs_close_custom(&file);
    const char discover_off[] = "name=NewName&dhcp=1&mode=1&ip=0.0.0.0&mask=0.0.0.0&gateway=0.0.0.0&artpoll=0";
    struct pbuf dp = {.payload = (void *)discover_off, .len = sizeof discover_off - 1, .tot_len = sizeof discover_off - 1};
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1, sizeof discover_off - 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &dp) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!starter_config.legacy_artpoll && !broadcast_discovery && !strcmp(response, "/api/config-saved.json"));
    /* Static address changes schedule a reconnect without a reboot. */
    starter_config = (struct node_config){.name = "Node", .ip = 0x0201020a, .mask = 0xff000000};
    const char static_change[] = "name=Node&dhcp=0&mode=0&ip=2.1.2.11&mask=255.0.0.0&gateway=0.0.0.0";
    struct pbuf sc = {.payload = (void *)static_change, .len = sizeof static_change - 1, .tot_len = sizeof static_change - 1};
    prior_resets = resets;
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1, sizeof static_change - 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &sc) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/network-saved.json") && resets == prior_resets && network_change_pending);
    assert(starter_config.ip == 0x0201020b);
    assert(httpd_post_begin(&conn1, "/api/reboot", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    network_change_pending = false;
    memcpy(starter_port_settings, saved_ports, sizeof saved_ports);
    const char live_ports[] = "p0p=1&p0u=42&p0m=1&p0l=2&p0t=3500&p0s=6&p0d=0&p0a=2.1.2.3&p0c=64&p0r=40000&p1p=2&p1u=12&p1m=0&p1l=0&p1t=2500&p1s=7&p1d=1&p1a=0.0.0.0&p1c=512&p1r=25000";
    struct pbuf lp = {.payload = (void *)live_ports, .len = sizeof live_ports - 1, .tot_len = sizeof live_ports - 1};
    prior_resets = resets;
    assert(httpd_post_begin(&conn1, "/api/ports", headers, sizeof headers - 1, sizeof live_ports - 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &lp) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/ports-saved.json") && resets == prior_resets);
    assert(starter_port_settings[0].slots == 64 && starter_port_settings[0].loss_timeout_ms == 3500);
    switch_locked = true;
    unsigned last_begins = begins, last_saves = saves;
    assert(httpd_post_begin(&conn1, "/api/reboot", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    assert(httpd_post_begin(&conn1, "/api/config", headers, sizeof headers - 1, sizeof form - 1,
                            response, sizeof response, &window) != ERR_OK);
    assert(begins == last_begins && saves == last_saves);
    switch_locked = false;
    uint8_t salt[ODN_SECURITY_SALT_SIZE] = {1}, key[ODN_SECURITY_KEY_SIZE] = {2};
    assert(odn_security_create(&starter_security, salt, key));
    assert(httpd_post_begin(&conn1, "/api/reboot", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    assert(httpd_post_begin(&conn1, "/api/capture0", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    const char wrong_key[] = "\r\nX-OpenDMX-Request: 1\r\nX-OpenDMX-Key: 0300000000000000000000000000000000000000000000000000000000000000\r\n";
    assert(httpd_post_begin(&conn1, "/api/reboot", wrong_key, sizeof wrong_key - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    assert(httpd_post_begin(&conn1, "/api/identify", headers, sizeof headers - 1, 1,
                            response, sizeof response, &window) != ERR_OK);
    const char good_key[] = "\r\nX-OpenDMX-Request: 1\r\nX-OpenDMX-Key: 0200000000000000000000000000000000000000000000000000000000000000\r\n";
    identify_body.payload = (void *)on;
    assert(httpd_post_begin(&conn1, "/api/identify", good_key, sizeof good_key - 1, 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &identify_body) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(identify_active && !strcmp(response, "/api/identify-saved.json"));
    assert(httpd_post_begin(&conn1, "/api/auth-check", good_key, sizeof good_key - 1, 0,
                            response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/auth-ok.json"));
    const char duplicate_key[] = "\r\nX-OpenDMX-Request: 1\r\nX-OpenDMX-Key: 0200000000000000000000000000000000000000000000000000000000000000\r\nX-OpenDMX-Key: 0200000000000000000000000000000000000000000000000000000000000000\r\n";
    assert(httpd_post_begin(&conn1, "/api/reboot", duplicate_key, sizeof duplicate_key - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    /* Password removal and setup take effect immediately without resetting. */
    unsigned reset_before_security = resets;
    uint8_t remove_password[] = {0};
    struct pbuf remove_packet = {.payload = remove_password, .len = 1, .tot_len = 1};
    assert(httpd_post_begin(&conn1, "/api/security", good_key, sizeof good_key - 1, 1,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &remove_packet) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/security-saved.json") && !starter_security.enabled && resets == reset_before_security);
    uint8_t setup[49] = {1, 1}; setup[17] = 2;
    struct pbuf setup_packet = {.payload = setup, .len = sizeof setup, .tot_len = sizeof setup};
    assert(httpd_post_begin(&conn1, "/api/security", headers, sizeof headers - 1, sizeof setup,
                            response, sizeof response, &window) == ERR_OK);
    assert(httpd_post_receive_data(&conn1, &setup_packet) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/security-saved.json") && starter_security.enabled && resets == reset_before_security);
    assert(httpd_post_begin(&conn1, "/api/auth-check", headers, sizeof headers - 1, 0,
                            response, sizeof response, &window) != ERR_OK);
    assert(httpd_post_begin(&conn1, "/api/auth-check", good_key, sizeof good_key - 1, 0,
                            response, sizeof response, &window) == ERR_OK);
    httpd_post_finished(&conn1, response, sizeof response);
    assert(!strcmp(response, "/api/auth-ok.json"));
    puts("web Flash guard checks passed");
}
