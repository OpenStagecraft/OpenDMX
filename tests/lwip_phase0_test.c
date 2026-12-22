#include "artnet_discovery.h"
#include "artnet_udp.h"
#include "sacn_udp.h"
#include "artnet_router.h"
#include "sacn_router.h"
#include "starter.h"
#include "stm32_tx.h"
#include <lwip/init.h>
#include <lwip/igmp.h>
#include <lwip/ip4.h>
#include <lwip/inet_chksum.h>
#include <lwip/pbuf.h>
#include <netif/ethernet.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t now_ms;
static unsigned updates[2], replies;
static uint32_t last_ip_destination;
static uint8_t last_udp_opcode;
static uint8_t last[2], reply[239];
static uint8_t starter_scenes[STARTER_PORT_COUNT][513];
const uint8_t *starter_scene_levels(unsigned port)
{ return port < STARTER_PORT_COUNT ? starter_scenes[port] + 1 : NULL; }
static bool auto_complete;
u32_t sys_now(void) { return now_ms; }
uint32_t odn_network_random(void) { return 0; }
bool odn_network_broadcast_address(uint32_t *address) { *address = 0xc0a801ff; return true; }
struct fake_port { struct odn_event_tx engine; unsigned index; uint32_t due, dma_due; bool armed, aborted; };
static struct fake_port fp[2];
static void fake_level(void *ctx, bool low) { (void)ctx; (void)low; }
static bool fake_dma(void *ctx, const uint8_t *frame, size_t length)
{ struct fake_port *p = ctx; assert(length == 513 && frame[0] == 0 && frame[512] == 0); ++updates[p->index]; last[p->index] = frame[1]; p->dma_due = now_ms + 1; return true; }
static void fake_wait(void *ctx) { (void)ctx; }
static void fake_stop(void *ctx) { (void)ctx; }
static void fake_timer(void *ctx, uint32_t delay)
{ struct fake_port *p = ctx; p->armed = delay != 0; p->due = now_ms * 1000u + delay; }
static const struct odn_event_tx_io txio = {fake_level, fake_dma, fake_wait, fake_stop, fake_timer};
bool odn_stm32_tx_init(unsigned port)
{ assert(port < 2); fp[port].index = port; odn_event_tx_init(&fp[port].engine, &txio, &fp[port]); return true; }
void odn_stm32_tx_reset(unsigned port) { odn_event_tx_reset(&fp[port].engine, now_ms * 1000u); fp[port].aborted = false; }
bool odn_stm32_tx_submit(unsigned port, const uint8_t *frame, size_t length)
{ return odn_event_tx_submit(&fp[port].engine, frame, length, now_ms * 1000u); }
enum odn_event_tx_state odn_stm32_tx_status(unsigned port) { return fp[port].engine.state; }
void odn_stm32_tx_pause(unsigned port) { odn_event_tx_pause(&fp[port].engine); }
void odn_stm32_tx_abort_pause(unsigned port) { odn_event_tx_abort_pause(&fp[port].engine); fp[port].aborted = true; }
void odn_stm32_tx_resume(unsigned port)
{ if (fp[port].aborted) odn_stm32_tx_reset(port); odn_event_tx_resume(&fp[port].engine); }
static void advance(uint32_t ms)
{
    now_ms = ms;
    for (unsigned i = 0; i < 2; ++i) {
        if (auto_complete && fp[i].engine.state == EVT_DMA && (int32_t)(now_ms - fp[i].dma_due) >= 0) {
            odn_event_tx_dma_done(&fp[i].engine, true, now_ms * 1000u);
            odn_event_tx_uart_done(&fp[i].engine, now_ms * 1000u);
        }
        if (fp[i].armed && (int32_t)(now_ms * 1000u - fp[i].due) >= 0) {
            fp[i].armed = false; odn_event_tx_timer(&fp[i].engine, now_ms * 1000u);
        }
    }
    starter_lighting_service(now_ms);
    starter_sacn_router_service(now_ms);
}
static err_t output(struct netif *n, struct pbuf *p, const ip4_addr_t *dest)
{
    (void)n;
    last_ip_destination = ip4_addr_get_u32(dest);
    uint8_t header[28], prefix[10];
    if (p->tot_len >= 38 && pbuf_copy_partial(p, prefix, sizeof prefix, 28) == sizeof prefix &&
        !memcmp(prefix, "Art-Net\0", 8)) last_udp_opcode = prefix[9];
    if (p->tot_len >= 28 && pbuf_copy_partial(p, header, 28, 0) == 28 && header[9] == 17 &&
        p->tot_len >= 28 + sizeof reply && pbuf_copy_partial(p, reply, sizeof reply, 28) == sizeof reply)
        ++replies;
    return ERR_OK;
}
static err_t init_netif(struct netif *n)
{ n->name[0] = 't'; n->name[1] = '0'; n->output = output; n->mtu = 1500; n->flags = NETIF_FLAG_IGMP | NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHERNET | NETIF_FLAG_ETHARP; n->hwaddr_len = 6; n->hwaddr[0] = 2; return ERR_OK; }
static void be16(uint8_t *p, unsigned v) { p[0] = v >> 8; p[1] = v; }
static void pdu(uint8_t *p, unsigned length) { be16(p, 0x7000u | length); }
static void inject(struct netif *n, uint32_t dst, uint16_t port, const uint8_t *data, size_t size)
{
    uint8_t ethernet[714] = {0}; uint8_t *packet = ethernet + 14; size_t total = 28 + size;
    assert(total + 14 <= sizeof ethernet);
    if ((dst & 0xf0000000u) == 0xe0000000u) {
        ethernet[0] = 1; ethernet[2] = 0x5e;
        ethernet[3] = (dst >> 16) & 0x7f; ethernet[4] = dst >> 8; ethernet[5] = dst;
    } else memcpy(ethernet, n->hwaddr, 6);
    ethernet[6] = 2; ethernet[11] = 10; ethernet[12] = 8; ethernet[13] = 0;
    packet[0] = 0x45; be16(packet + 2, total); packet[8] = 64; packet[9] = 17;
    packet[12] = 192; packet[13] = 168; packet[14] = 1; packet[15] = 10;
    packet[16] = dst >> 24; packet[17] = dst >> 16; packet[18] = dst >> 8; packet[19] = dst;
    uint16_t checksum = inet_chksum(packet, 20); memcpy(packet + 10, &checksum, 2);
    be16(packet + 20, 6454); be16(packet + 22, port); be16(packet + 24, 8 + size);
    memcpy(packet + 28, data, size);
    struct pbuf *p = pbuf_alloc(PBUF_RAW, (u16_t)(total + 14), PBUF_RAM);
    assert(p && pbuf_take(p, ethernet, (u16_t)(total + 14)) == ERR_OK);
    assert(ethernet_input(p, n) == ERR_OK);
}
int main(void)
{
    struct netif n = {0}; ip4_addr_t ip, mask, gateway;
    IP4_ADDR(&ip, 192,168,1,2); IP4_ADDR(&mask, 255,255,255,0); IP4_ADDR(&gateway, 0,0,0,0);
    lwip_init(); assert(netif_add(&n, &ip, &mask, &gateway, NULL, init_netif, ip4_input));
    netif_set_default(&n); netif_set_up(&n); netif_set_link_up(&n);
    assert(odn_artnet_udp_init(NULL) && starter_artnet_router_init());
    odn_artnet_discovery_init(&n, "Node", starter_artnet_routes(), starter_artnet_port_status, NULL);
    assert(odn_sacn_udp_init(&n, NULL, NULL) && starter_sacn_router_init());
    assert(starter_port_configure(1, STARTER_PORT_SACN, 1));
    uint8_t artdmx[] = {'A','r','t','-','N','e','t',0,0,0x50,0,14,0,0,0,0,0,2,42,99};
    inject(&n, 0xc0a80102, 6454, artdmx, sizeof artdmx);
    advance(2); advance(3); advance(4);
    assert(updates[0] == 1 && last[0] == 42 && updates[1] == 0);
    uint8_t sacn[128] = {0}; sacn[1] = 16; memcpy(sacn + 4, "ASC-E1.17\0\0\0", 12);
    pdu(sacn + 16, 112); sacn[21] = 4; pdu(sacn + 38, 90); sacn[43] = 2;
    sacn[108] = 100; sacn[114] = 1; pdu(sacn + 115, 13);
    sacn[117] = 2; sacn[118] = 0xa1; sacn[122] = 1; sacn[124] = 3; sacn[126] = 55; sacn[127] = 99;
    inject(&n, 0xefff0001, 5568, sacn, sizeof sacn);
    advance(6); advance(7); advance(8);
    assert(updates[1] == 1 && last[1] == 55);
    sacn[126] = 66;
    ++sacn[111];
    inject(&n, 0xc0a80102, 5568, sacn, sizeof sacn); /* unicast, while frame is in flight */
    assert(updates[1] == 1 && last[1] == 55);
    now_ms = 9;
    for (unsigned i = 0; i < 2; ++i) {
        odn_event_tx_dma_done(&fp[i].engine, true, now_ms * 1000u);
        odn_event_tx_uart_done(&fp[i].engine, now_ms * 1000u);
    }
    uint8_t poll[] = {'A','r','t','-','N','e','t',0,0,0x20,0,14,0,0};
    inject(&n, 0xc0a80102, 6454, poll, sizeof poll);
    odn_artnet_discovery_service(now_ms);
    assert(replies == 1 && reply[8] == 0 && reply[9] == 0x21 && reply[173] == 1 && reply[190] == 0);
    advance(27); advance(28); advance(29);
    advance(31); advance(32); advance(33);
    assert(updates[0] == 2 && updates[1] == 2 && last[0] == 42 && last[1] == 66);
    starter_lighting_flash_begin();
    assert(fp[0].engine.state == EVT_PAUSED && fp[1].engine.state == EVT_PAUSED);
    artdmx[18] = 77; sacn[126] = 88; ++sacn[111];
    inject(&n, 0xc0a80102, 6454, artdmx, sizeof artdmx);
    inject(&n, 0xefff0001, 5568, sacn, sizeof sacn);
    assert(updates[0] == 2 && updates[1] == 2);
    assert(starter_artnet_stats.rejected_outputs == 1 && starter_sacn_stats.rejected_outputs == 1);
    starter_lighting_flash_end();
    advance(35); advance(36); advance(37);
    assert(updates[0] == 3 && updates[1] == 3 && last[0] == 42 && last[1] == 66);
    /* Sustained host simulation with both streams and periodic Flash pauses. */
    auto_complete = true; fp[0].dma_due = fp[1].dma_due = 38;
    for (uint32_t t = 38; t <= 2038; ++t) {
        now_ms = t;
        if (t % 10 == 0) {
            artdmx[18] = (uint8_t)t; sacn[126] = (uint8_t)(t + 1);
            ++sacn[111];
            inject(&n, 0xc0a80102, 6454, artdmx, sizeof artdmx);
            inject(&n, 0xefff0001, 5568, sacn, sizeof sacn);
        }
        if (t % 333 == 0) { starter_lighting_flash_begin(); starter_lighting_flash_end(); }
        advance(t);
    }
    assert(updates[0] > 60 && updates[1] > 60);
    assert(starter_lighting_missed(0, now_ms) == 0 && starter_lighting_missed(1, now_ms) == 0);
    ip4_addr_t group; IP4_ADDR(&group, 239,255,0,1);
    assert(igmp_lookfor_group(&n, &group));
    netif_set_link_down(&n); assert(!netif_is_link_up(&n));
    netif_set_link_up(&n); assert(netif_is_link_up(&n) && igmp_lookfor_group(&n, &group));
    now_ms = 2040; artdmx[18] = 123; sacn[126] = 124; ++sacn[111];
    inject(&n, 0xc0a80102, 6454, artdmx, sizeof artdmx);
    inject(&n, 0xefff0001, 5568, sacn, sizeof sacn);
    for (uint32_t t = 2040; t < 2100; ++t) advance(t);
    assert(last[0] == 123 && last[1] == 124);
    /* The Art-Net socket can transmit to the interface's directed broadcast. */
    ip_addr_t broadcast; IP_ADDR4(&broadcast, 192,168,1,255);
    assert(odn_artnet_udp_send(&broadcast, artdmx, sizeof artdmx));
    assert(last_ip_destination == ip4_addr_get_u32(ip_2_ip4(&broadcast)));
    odn_artnet_discovery_set_broadcast(true);
    odn_artnet_discovery_service(now_ms);
    assert(last_udp_opcode == 0x20 && last_ip_destination == ip4_addr_get_u32(ip_2_ip4(&broadcast)));
    unsigned previous_replies = replies;
    inject(&n, 0xc0a80102, 6454, poll, sizeof poll);
    odn_artnet_discovery_service(now_ms);
    assert(replies == previous_replies + 2 && last_udp_opcode == 0x21 &&
           last_ip_destination == ip4_addr_get_u32(ip_2_ip4(&broadcast)));
    puts("real lwIP Art-Net and sACN integration checks passed");
}
