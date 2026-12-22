#ifndef OPEN_DMX_STARTER_H
#define OPEN_DMX_STARTER_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "port_config.h"
#include "security.h"

enum { STARTER_PORT_COUNT = 2 };

struct node_config {
    char name[24];
    uint32_t ip;
    uint32_t mask;
    uint32_t gateway;
    uint8_t dhcp;
    uint8_t auto_mode; /* 0 custom/DHCP, 1 Art-Net 2/8, 2 Art-Net 10/8 */
    uint8_t legacy_artpoll; /* formerly reserved; 0 for existing configurations */
    uint8_t reserved;
};

extern struct node_config starter_config;
extern struct odn_port_config starter_port_settings[STARTER_PORT_COUNT];
/* Returns 512 flash-backed levels, or NULL for the default blackout scene.
 * The pointer is borrowed until the next configuration save or reset. */
const uint8_t *starter_scene_levels(unsigned port);
extern struct odn_security_config starter_security;
bool starter_port_settings_valid(const struct odn_port_config *ports);
bool starter_port_settings_save(const struct odn_port_config *ports);
bool starter_scene_save(unsigned port, const uint8_t levels[512]);
bool starter_security_save(const struct odn_security_config *security);

bool starter_config_valid(const struct node_config *config);
bool starter_config_save(const struct node_config *config);
void starter_config_load(void);
void starter_check_reset_button(void);
void starter_service(uint32_t now);
bool starter_reset_pending(void);
void starter_schedule_reset(uint32_t now);
bool starter_lighting_update(unsigned port, const uint8_t *frame, size_t length);
/* Copy the last accepted network levels, before output switch/loss overrides. */
bool starter_lighting_snapshot(unsigned port, uint8_t levels[512]);
/* Source-table recomputation does not count as fresh network activity. */
bool starter_lighting_recompute(unsigned port, const uint8_t *frame, size_t length);
void starter_lighting_switch_blackout(unsigned port, bool active);
/* Caller must request a test only for a currently configured output route. */
void starter_lighting_switch_test(unsigned port, bool active);
void starter_lighting_switch_scene(unsigned port, bool active);
/* Refresh an active scene override after its saved values change. */
void starter_lighting_scene_changed(unsigned port);
void starter_lighting_disable(unsigned port);
bool starter_lighting_loss_set(unsigned port, enum odn_port_loss mode, uint32_t timeout_ms);
bool starter_lighting_format_set(unsigned port, uint16_t slots, uint32_t refresh_us);
void starter_lighting_service(uint32_t now_ms);
uint32_t starter_lighting_missed(unsigned port, uint32_t now_ms);
void starter_lighting_flash_begin(void);
void starter_lighting_flash_end(void);

#endif
