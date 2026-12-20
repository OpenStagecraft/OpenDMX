#ifndef ODN_NETWORK_LWIP_HOOKS_H
#define ODN_NETWORK_LWIP_HOOKS_H

/* Request a broadcast reply while the interface has no configured address. */
#define LWIP_HOOK_DHCP_APPEND_OPTIONS(interface, client, state, message, type, length) \
    do { \
        if (ip4_addr_isany_val(*netif_ip4_addr(interface))) { \
            (message)->flags = lwip_htons(0x8000u); \
        } \
    } while (0)

#endif
