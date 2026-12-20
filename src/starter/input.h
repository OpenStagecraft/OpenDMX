#ifndef ODN_STARTER_INPUT_H
#define ODN_STARTER_INPUT_H
#include <stdbool.h>
#include <stdint.h>
struct starter_input_stats {
    uint32_t frames, invalid, uart_errors, overflows, forwarded, send_failures, send_failures_offline;
};
/* Start configured Art-Net inputs after the output routers are initialized. */
void starter_input_init(void);
void starter_input_service(uint32_t now_ms);
/* Update active input source names after a live node-name change. */
void starter_input_set_name(const char *name);
void starter_input_set_timeout(unsigned port, uint32_t timeout_ms);
/* Schedule safe stop/restart of selected ports after settings are saved. */
bool starter_input_reconfigure(unsigned mask);
bool starter_input_reconfigure_pending(unsigned port);
bool starter_input_active(unsigned port);
bool starter_input_artnet(unsigned port, uint16_t *universe, uint8_t *status);
bool starter_input_get_stats(unsigned port, struct starter_input_stats *stats);
/* Copy the last valid null-start-code frame, zero-padded to 512 channels. */
bool starter_input_snapshot(unsigned port, uint8_t levels[512]);
void starter_input_flash_begin(void);
void starter_input_flash_end(void);
#endif
