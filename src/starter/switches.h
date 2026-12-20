#ifndef ODN_STARTER_SWITCHES_H
#define ODN_STARTER_SWITCHES_H
#include <stdbool.h>
#include <stdint.h>
void starter_switches_init(uint32_t now_ms);
void starter_switches_service(uint32_t now_ms);
bool starter_switch_active(unsigned port);
bool starter_switch_locked(void);
#endif
