#include <stdbool.h>
#include <stdint.h>

#include <libopencm3/cm3/systick.h>
#include <libopencm3/ethernet/mac.h>
#include <libopencm3/stm32/desig.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/iwdg.h>

#include <lwip/apps/httpd.h>
#include <lwip/dhcp.h>
#include <lwip/etharp.h>
#include <lwip/init.h>
#include <lwip/sys.h>
#include <lwip/timeouts.h>
#include <netif/ethernet.h>

#include "boards/board.h"
#include "diagnostics.h"
#include "odn_flash.h"
#include "phy_reset.h"
#include "network_change.h"

#include "../starter/starter.h"
#include "artnet_udp.h"
#include "artnet_discovery.h"
#include "sacn_udp.h"
#include "../starter/artnet_router.h"
#include "../starter/sacn_router.h"
#include "../starter/switches.h"
#include "../starter/input.h"
#include "../starter/identify.h"
#include "../starter/network_address.h"
#include "odn_artnet_identity.h"

static bool apply_saved_ports(void)
{
    bool ready = true;
    for (unsigned i = 0; i < STARTER_PORT_COUNT; ++i) {
        const struct odn_port_config *p = &starter_port_settings[i];
        /* Direction control starts each configured port only after routes are quiet. */
        enum starter_lighting_protocol protocol = STARTER_PORT_DISABLED;
        if (!starter_port_configure(i, protocol, p->universe) ||
            !starter_artnet_merge_set(i, p->merge == ODN_PORT_LTP ? STARTER_ARTNET_LTP : STARTER_ARTNET_HTP) ||
            !starter_lighting_format_set(i, p->slots, p->refresh_us) ||
            !starter_lighting_loss_set(i, p->loss, p->loss_timeout_ms)) {
            /* Do not leave a different default route active on failure. */
            (void)starter_port_configure(i, STARTER_PORT_DISABLED, 0);
            ready = false;
        }
    }
    return ready;
}

enum { FRAME_SIZE = 1536, TX_SLOTS = 2, RX_SLOTS = 4 };

volatile struct odn_diagnostics odn_diagnostics;
#ifdef ODN_DEBUG
volatile struct odn_debug_report odn_debug_report;
#define DEBUG_SET(field, value) (odn_debug_report.field = (value))
#else
#define DEBUG_SET(field, value) ((void)0)
#endif
extern uint8_t _ebss;

/* The libopencm3 descriptor initializer sets the current DMA ring pointers. */
extern uint32_t TxBD;
extern uint32_t RxBD;

static struct netif ethernet;
bool odn_network_ready(void)
{
    return netif_default && netif_is_up(netif_default) && netif_is_link_up(netif_default) &&
           !ip4_addr_isany_val(*netif_ip4_addr(netif_default));
}
bool odn_network_broadcast_address(uint32_t *address)
{
    if (!odn_network_ready()) return false;
    return odn_ipv4_broadcast(lwip_ntohl(ip4_addr_get_u32(netif_ip4_addr(netif_default))),
                              lwip_ntohl(ip4_addr_get_u32(netif_ip4_netmask(netif_default))), address);
}
static uint32_t random_state;
static _Alignas(4) uint8_t dma_memory[(TX_SLOTS + RX_SLOTS) * (FRAME_SIZE + ETH_DES_STD_SIZE)];

void sys_tick_handler(void);
void sys_tick_handler(void)
{
    uint32_t sp;
    __asm__ volatile ("mrs %0, msp" : "=r" (sp));
    uint32_t static_end = (uint32_t)(uintptr_t)&_ebss;
    uint32_t gap = sp > static_end ? sp - static_end : 0;
    if (gap < odn_diagnostics.sampled_ram_gap) odn_diagnostics.sampled_ram_gap = gap;
    ++odn_diagnostics.uptime_ms;
}

u32_t sys_now(void)
{
    return odn_diagnostics.uptime_ms;
}

uint32_t odn_network_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static uint64_t generate_mac(uint8_t mac[6])
{
    uint32_t id[3];
    desig_get_unique_id(id);
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned int word = 0; word < 3; ++word) {
        for (unsigned int shift = 0; shift < 32; shift += 8) {
            hash ^= (id[word] >> shift) & UINT8_MAX;
            hash *= UINT64_C(1099511628211);
        }
    }
    mac[0] = 0x02;
    for (unsigned int i = 1; i < ETH_HWADDR_LEN; ++i) {
        mac[i] = hash >> (8 * (i - 1));
    }
    return hash;
}
static void set_mac_address(struct netif *interface)
{
    interface->hwaddr_len = ETH_HWADDR_LEN;
    const uint64_t hash = generate_mac(interface->hwaddr);
    random_state = (uint32_t)(hash ^ (hash >> 32));
    if (random_state == 0) {
        random_state = 1;
    }
    const uint8_t *mac = interface->hwaddr;
    ETH_MACAHR(0) = ((uint32_t)mac[5] << 8) | mac[4];
    ETH_MACALR(0) = ((uint32_t)mac[3] << 24) | ((uint32_t)mac[2] << 16) |
                    ((uint32_t)mac[1] << 8) | mac[0];
}

static bool wait_for_bits(volatile uint32_t *reg, uint32_t mask, bool set)
{
    const uint32_t started = sys_now();
    do {
        if (((*reg & mask) != 0) == set) {
            return true;
        }
    } while (sys_now() - started < 20);
    return false;
}

static uint32_t read_phy(unsigned int reg)
{
    ETH_MACMIIAR = ETH_MACMIIAR_CR_HCLK_DIV_42 | (BOARD_ETH_PHY_ADDRESS << ETH_MACMIIAR_PA_SHIFT) |
                   (reg << ETH_MACMIIAR_MR_SHIFT) | ETH_MACMIIAR_MB;
    if (!wait_for_bits(&ETH_MACMIIAR, ETH_MACMIIAR_MB, false)) {
        return UINT32_MAX;
    }
    return ETH_MACMIIDR & UINT16_MAX;
}
static uint32_t phy_read_cb(void *ctx, unsigned int reg)
{ (void)ctx; return read_phy(reg); }
static bool phy_write_cb(void *ctx, unsigned int reg, uint16_t value)
{
    (void)ctx;
    ETH_MACMIIDR = value;
    ETH_MACMIIAR = ETH_MACMIIAR_CR_HCLK_DIV_42 | (BOARD_ETH_PHY_ADDRESS << ETH_MACMIIAR_PA_SHIFT) |
                   (reg << ETH_MACMIIAR_MR_SHIFT) | ETH_MACMIIAR_MW | ETH_MACMIIAR_MB;
    return wait_for_bits(&ETH_MACMIIAR, ETH_MACMIIAR_MB, false);
}
static uint32_t phy_now_cb(void *ctx) { (void)ctx; return sys_now(); }

static bool start_mac(void)
{
    rcc_periph_clock_enable(RCC_AFIO);
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_GPIOC);

    DEBUG_SET(stage, ODN_DEBUG_PLL3);
    /* The HSE-to-72 MHz profile sets PREDIV2 to /5 for a 25 MHz HSE. */
    rcc_set_pll3_multiplication_factor(RCC_CFGR2_PLL3MUL_PLL3_CLK_MUL10);
    rcc_osc_on(RCC_PLL3);
    if (!wait_for_bits(&RCC_CR, RCC_CR_PLL3RDY, true)) {
        return false;
    }
    rcc_set_mco(RCC_CFGR_MCO_PLL3);
    gpio_set_mode(BOARD_ETH_MCO_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL,
                  BOARD_ETH_MCO_PIN);

    /* PHY loopback verified the default PA7/PC4/PC5 receive route. */
    AFIO_MAPR = BOARD_ETH_AFIO | BOARD_DMX_AFIO;
    gpio_set_mode(BOARD_ETH_MDIO_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL,
                  BOARD_ETH_MDIO_PIN);
    gpio_set_mode(BOARD_ETH_MDC_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL,
                  BOARD_ETH_MDC_PIN);
    gpio_set_mode(BOARD_ETH_TX_PORT, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL,
                  BOARD_ETH_TX_PINS);

    rcc_periph_clock_enable(RCC_ETHMAC);
    rcc_periph_clock_enable(RCC_ETHMACTX);
    rcc_periph_clock_enable(RCC_ETHMACRX);

    DEBUG_SET(stage, ODN_DEBUG_MAC_RESET);
    ETH_DMABMR = ETH_DMABMR_SR;
    if (!wait_for_bits(&ETH_DMABMR, ETH_DMABMR_SR, false)) {
        return false;
    }
    const uint32_t started = sys_now();
    for (;;) {
        const uint32_t id1 = read_phy(2);
        const uint32_t id2 = read_phy(3);
        DEBUG_SET(phy_id, (id1 << 16) | id2);

        if (id1 == 0x0007 && (id2 & 0xfff0) == 0xc0f0) {
            break;
        }
        const uint32_t attempt = sys_now();
        if (attempt - started >= 750) {
            return false;
        }
        while (sys_now() - attempt < 10) {
        }
    }

    /* The MCU supplies the PHY clock. Reset the PHY after that clock is stable;
     * an MCU-only reset can otherwise leave it in a bad receive state. */
    const struct odn_phy_reset_io phy = {phy_read_cb, phy_write_cb, phy_now_cb, NULL};
    if (!odn_phy_soft_reset(&phy)) return false;

    ETH_MACCR = ETH_MACCR_FES | ETH_MACCR_DM;
    /* Accept multicast MACs; lwIP IGMP still filters IP group membership. */
    ETH_MACFFR |= ETH_MACFFR_PAM;
    ETH_DMAOMR = ETH_DMAOMR_RSF | ETH_DMAOMR_TSF;
    eth_desc_init(dma_memory, TX_SLOTS, RX_SLOTS, FRAME_SIZE, FRAME_SIZE, false);
    return true;
}

#ifdef ODN_DEBUG
/* Sample descriptor ownership; DMA can change it between samples. */
static void debug_sample_descriptors(void)
{
    uint32_t desc = RxBD, rx = 0, tx = 0;
    for (unsigned i = 0; i < RX_SLOTS; ++i) {
        if (!(ETH_DES0(desc) & ETH_RDES0_OWN)) ++rx;
        desc = ETH_DES3(desc);
    }
    desc = TxBD;
    for (unsigned i = 0; i < TX_SLOTS; ++i) {
        if (ETH_DES0(desc) & ETH_TDES0_OWN) ++tx;
        desc = ETH_DES3(desc);
    }
    if (rx > odn_debug_report.rx_descriptor_peak) odn_debug_report.rx_descriptor_peak = rx;
    if (tx > odn_debug_report.tx_descriptor_peak) odn_debug_report.tx_descriptor_peak = tx;
}
#endif

static err_t send_frame(struct netif *interface, struct pbuf *packet)
{
    (void)interface;
    if (packet->tot_len > FRAME_SIZE) {
        return ERR_BUF;
    }
    const uint32_t descriptor = TxBD;
    if (ETH_DES0(descriptor) & ETH_TDES0_OWN) {
        ++odn_diagnostics.tx_busy;
        return ERR_MEM;
    }
    if (pbuf_copy_partial(packet, (void *)ETH_DES2(descriptor), packet->tot_len, 0) !=
        packet->tot_len) {
        return ERR_BUF;
    }
    ETH_DES1(descriptor) = packet->tot_len;
    __asm__ volatile ("dmb" ::: "memory");
    ETH_DES0(descriptor) = ETH_TDES0_TCH | ETH_TDES0_FS | ETH_TDES0_LS | ETH_TDES0_OWN;
    TxBD = ETH_DES3(descriptor);
    __asm__ volatile ("dmb" ::: "memory");
    ETH_DMASR = ETH_DMASR_TBUS;
    ETH_DMATPDR = 1;
    ++odn_diagnostics.tx_frames;
#ifdef ODN_DEBUG
    debug_sample_descriptors();
#endif
    return ERR_OK;
}

static void retry_pending_transmit(void)
{
    if ((ETH_DMASR & ETH_DMASR_TPS) == ETH_DMASR_TPS_SUSPEND) {
        const uint32_t descriptor = ETH_DMACHTDR;
        if (descriptor != 0 && (ETH_DES0(descriptor) & ETH_TDES0_OWN)) {
            ETH_DMASR = ETH_DMASR_TBUS;
            ETH_DMATPDR = 1;
        }
    }
}

static void receive_frames(void)
{
#ifdef ODN_DEBUG
    debug_sample_descriptors();
#endif
    for (unsigned int i = 0; i < RX_SLOTS; ++i) {
        const uint32_t descriptor = RxBD;
        const uint32_t status = ETH_DES0(descriptor);
        if (status & ETH_RDES0_OWN) {
            break;
        }
        const uint32_t length = (status & ETH_RDES0_FL) >> ETH_RDES0_FL_SHIFT;
        struct pbuf *packet = NULL;
        if ((status & (ETH_RDES0_FS | ETH_RDES0_LS | ETH_RDES0_ES)) ==
                (ETH_RDES0_FS | ETH_RDES0_LS) &&
            length >= 18 && length <= FRAME_SIZE) {
            /* DMA reports the wire length including the four-byte FCS. */
            packet = pbuf_alloc(PBUF_RAW, length - 4, PBUF_POOL);
            if (packet != NULL) {
                pbuf_take(packet, (const void *)ETH_DES2(descriptor), length - 4);
            }
        }
        RxBD = ETH_DES3(descriptor);
        __asm__ volatile ("dmb" ::: "memory");
        ETH_DES0(descriptor) = ETH_RDES0_OWN;
        if (packet == NULL) {
            ++odn_diagnostics.rx_dropped;
        } else if (ethernet.input(packet, &ethernet) == ERR_OK) {
            ++odn_diagnostics.rx_frames;
        } else {
            pbuf_free(packet);
            ++odn_diagnostics.rx_dropped;
        }
    }
    if (ETH_DMASR & ETH_DMASR_RBUS) {
        ETH_DMASR = ETH_DMASR_RBUS;
        ETH_DMARPDR = 0;
    }
}

static err_t init_netif(struct netif *interface)
{
    interface->name[0] = 'r';
    interface->name[1] = 'm';
    interface->hostname = starter_config.name;
    interface->output = etharp_output;
    interface->linkoutput = send_frame;
    interface->mtu = 1500;
    interface->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_ETHERNET | NETIF_FLAG_IGMP;
    set_mac_address(interface);
    return ERR_OK;
}

static void poll_link(void)
{
    read_phy(1); /* Link status is latch-low. Use the second read. */
    const uint32_t status = read_phy(1);
    const uint32_t special = read_phy(31);
    odn_diagnostics.phy_basic_status = status;
    odn_diagnostics.phy_special_status = special;
    const bool link = status < UINT16_MAX && special < UINT16_MAX && (status & (1u << 2));
    if (link && !netif_is_link_up(&ethernet)) {
        const uint32_t speed = (special >> 2) & 7;
        ETH_MACCR = (ETH_MACCR & ~(ETH_MACCR_DM | ETH_MACCR_FES)) |
                    ((speed & 4) ? ETH_MACCR_DM : 0) | ((speed & 2) ? ETH_MACCR_FES : 0);
        netif_set_link_up(&ethernet);
    } else if (!link && netif_is_link_up(&ethernet)) {
        netif_set_link_down(&ethernet);
    }
}

int main(void)
{
    DEBUG_SET(stage, ODN_DEBUG_CLOCKS);
    odn_diagnostics.sampled_ram_gap = UINT32_MAX;
    odn_diagnostics.reset_flags = RCC_CSR & RCC_CSR_RESET_FLAGS;
    RCC_CSR |= RCC_CSR_RMVF;
    board_dmx_receive_mode();
    const volatile uint32_t *boot_info = (const volatile uint32_t *)ODN_BOOT_INFO_ADDRESS;
    if (boot_info[0] == ODN_BOOT_WATCHDOG_MAGIC && boot_info[1] == ~ODN_BOOT_WATCHDOG_MAGIC) {
        iwdg_start();
        iwdg_set_period_ms(16000);
        odn_diagnostics.watchdog_enabled = 1;
    }
    rcc_clock_setup_pll(&rcc_hse_configs[BOARD_CLOCK]);
    systick_set_clocksource(STK_CSR_CLKSOURCE_AHB);
    systick_set_reload(rcc_ahb_frequency / 1000 - 1);
    systick_clear();
    systick_interrupt_enable();
    systick_counter_enable();

    bool use_dhcp = true;
    ip4_addr_t ip = {0}, mask = {0}, gateway = {0};
    rcc_osc_on(RCC_HSI);
    starter_config_load();
    starter_check_reset_button();
    starter_switches_init(sys_now());
    starter_identify_init();
    use_dhcp = starter_config.dhcp != 0;
    if (starter_config.auto_mode) {
        uint8_t mac[6];
        (void)generate_mac(mac);
        uint32_t address = odn_artnet_automatic_address(mac, ODN_ARTNET_OEM_CODE,
                                                        starter_config.auto_mode == 1 ? 2 : 10);
        ip4_addr_set_u32(&ip, lwip_htonl(address));
        ip4_addr_set_u32(&mask, lwip_htonl(UINT32_C(0xff000000)));
    } else if (!use_dhcp) {
        ip4_addr_set_u32(&ip, lwip_htonl(starter_config.ip));
        ip4_addr_set_u32(&mask, lwip_htonl(starter_config.mask));
        ip4_addr_set_u32(&gateway, lwip_htonl(starter_config.gateway));
    }
    if (start_mac()) {
        DEBUG_SET(stage, ODN_DEBUG_STACK);
        lwip_init();
        if (netif_add(&ethernet, &ip, &mask, &gateway, NULL, init_netif, ethernet_input) != NULL) {
            netif_set_default(&ethernet);
            netif_set_up(&ethernet);
            eth_start();
            if (!use_dhcp || dhcp_start(&ethernet) == ERR_OK) {
                httpd_init();
                bool artnet_ready = odn_artnet_udp_init(NULL) && starter_artnet_router_init();
                if (artnet_ready) {
                    odn_artnet_discovery_init(&ethernet, starter_config.name, starter_artnet_routes(), starter_artnet_port_status, starter_input_artnet);
                    odn_artnet_discovery_set_broadcast(starter_config.legacy_artpoll != 0);
                }
                bool ports_ready = artnet_ready && odn_sacn_udp_init(&ethernet, NULL, NULL) && starter_sacn_router_init();
                if (ports_ready) ports_ready = apply_saved_ports();
                if (ports_ready) starter_input_init();

                DEBUG_SET(stage, ODN_DEBUG_RUNNING);
                uint32_t last_link_poll = sys_now() - 250;
                uint32_t last_phy_errors = sys_now() - 1000;
                for (;;) {
                    const uint32_t now = sys_now();
                    if (odn_diagnostics.watchdog_enabled) iwdg_reset();
                    if (now - last_link_poll >= 250) {
                        last_link_poll = now;
                        poll_link();
                    }
                    if (now - last_phy_errors >= 1000) {
                        last_phy_errors = now;
                        const uint32_t errors = read_phy(26);
                        odn_diagnostics.phy_symbol_valid = errors <= UINT16_MAX;
                        if (odn_diagnostics.phy_symbol_valid) odn_diagnostics.phy_symbol_errors = errors;
                    }
                    retry_pending_transmit();
                    receive_frames();
                    sys_check_timeouts();
                    starter_service(now);
                    odn_network_change_service(sys_now());
                    starter_switches_service(now);
                    starter_input_service(now);
                    for (unsigned port = 0; port < STARTER_PORT_COUNT; ++port) {
                        starter_lighting_switch_blackout(port,
                            starter_port_settings[port].switch_action == ODN_SWITCH_BLACKOUT &&
                            starter_switch_active(port));
                        enum starter_lighting_protocol route; uint16_t universe;
                        bool output = starter_port_get(port, &route, &universe) && route != STARTER_PORT_DISABLED;
                        starter_lighting_switch_test(port, output &&
                            starter_port_settings[port].switch_action == ODN_SWITCH_TEST && starter_switch_active(port));
                        starter_lighting_switch_scene(port, output &&
                            starter_port_settings[port].switch_action == ODN_SWITCH_SCENE && starter_switch_active(port));
                    }
                    /* Packet and DMX callbacks may have sampled a later tick than the
                     * loop-start timestamp. Service timeouts using fresh ticks. */
                    starter_lighting_service(sys_now());
                    starter_artnet_router_service(sys_now());
                    starter_sacn_router_service(sys_now());
                    odn_artnet_discovery_service(now);
#ifdef ODN_DEBUG
                    odn_debug_report.ipv4 = lwip_ntohl(ip4_addr_get_u32(netif_ip4_addr(&ethernet)));
                    odn_debug_report.netmask = lwip_ntohl(ip4_addr_get_u32(netif_ip4_netmask(&ethernet)));
                    odn_debug_report.gateway = lwip_ntohl(ip4_addr_get_u32(netif_ip4_gw(&ethernet)));
                    odn_debug_report.dma_status = ETH_DMASR;
#endif
                }
            }
        }
    }

    for (;;) {
        __asm__ volatile ("wfi");
    }
}
