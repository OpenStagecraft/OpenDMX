#ifndef ODN_SWITCH_DEBOUNCE_H
#define ODN_SWITCH_DEBOUNCE_H
#include <stdbool.h>
#include <stdint.h>
struct odn_switch_debounce { bool active, candidate; uint32_t since_ms; };
void odn_switch_debounce_init(struct odn_switch_debounce *state, bool active, uint32_t now_ms);
void odn_switch_debounce_update(struct odn_switch_debounce *state, bool raw_active, uint32_t now_ms);
#endif
