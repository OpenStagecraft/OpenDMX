#ifndef ODN_NETWORK_DIAGNOSTICS_H
#define ODN_NETWORK_DIAGNOSTICS_H
#include <stdint.h>
#include <stdbool.h>
/* True only while the default interface is up, linked, and has an IPv4 address. */
bool odn_network_ready(void);
bool odn_network_broadcast_address(uint32_t *address);
/* Runtime counters and link status reported by the management API. */
struct odn_diagnostics {
    uint32_t uptime_ms, phy_basic_status, phy_special_status;
    uint32_t rx_frames, tx_frames, rx_dropped, tx_busy;
    uint32_t phy_symbol_errors, phy_symbol_valid;
    uint32_t reset_flags; /* Raw RCC reset-cause bits captured once at startup. */
    uint32_t watchdog_enabled;
    uint32_t sampled_ram_gap;
};
extern volatile struct odn_diagnostics odn_diagnostics;
#ifdef ODN_DEBUG
/* Optional read-only SWD status; consult the matching build's ELF for address. */
enum odn_debug_stage { ODN_DEBUG_CLOCKS = 1, ODN_DEBUG_PLL3, ODN_DEBUG_MAC_RESET,
                       ODN_DEBUG_STACK, ODN_DEBUG_RUNNING };
struct odn_debug_report {
    uint32_t stage, phy_id, ipv4, netmask, gateway, dma_status;
    uint32_t rx_descriptor_peak, tx_descriptor_peak;
};
extern volatile struct odn_debug_report odn_debug_report;
#endif
#endif
