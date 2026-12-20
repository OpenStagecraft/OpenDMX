#include "sacn_udp.h"
#include <lwip/igmp.h>
#include <lwip/pbuf.h>
#include <lwip/udp.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
const ip_addr_t ip_addr_any = {0};
static struct udp_pcb pcb;
static struct netif iface;
static udp_recv_fn rx;
static void *rx_arg;
static unsigned joins, leaves, freed, received;
static bool fail_join, fail_leave;
static uint8_t a, b, c, d;
static struct pbuf sendbuf;
static uint8_t senddata[638];
static unsigned sent;
static bool no_buffer, send_error;
struct udp_pcb *udp_new(void) { return &pcb; }
void udp_remove(struct udp_pcb *p) { (void)p; }
err_t udp_bind(struct udp_pcb *p, const ip_addr_t *addr, u16_t port)
{ assert(p == &pcb && addr == IP_ADDR_ANY && port == 5568); return ERR_OK; }
void udp_recv(struct udp_pcb *p, udp_recv_fn fn, void *arg) { assert(p == &pcb); rx = fn; rx_arg = arg; }
u8_t pbuf_free(struct pbuf *p) { assert(p); ++freed; return 1; }
struct pbuf *pbuf_alloc(pbuf_layer layer, u16_t n, pbuf_type type)
{ assert(layer == PBUF_TRANSPORT && type == PBUF_RAM && n <= sizeof senddata); if (no_buffer) return NULL; sendbuf.payload = senddata; sendbuf.len = sendbuf.tot_len = n; return &sendbuf; }
err_t pbuf_take(struct pbuf *p, const void *src, u16_t n)
{ assert(p == &sendbuf && n == p->len); memcpy(senddata, src, n); return ERR_OK; }
err_t udp_sendto(struct udp_pcb *p, struct pbuf *b, const ip_addr_t *dst, u16_t port)
{ assert(p == &pcb && b == &sendbuf && dst == &ip_addr_any && port == 5568); ++sent; return send_error ? ERR_RTE : ERR_OK; }
u16_t pbuf_copy_partial(const struct pbuf *p, void *dst, u16_t len, u16_t offset)
{
    uint8_t *out = dst; u16_t done = 0;
    while (p && offset >= p->len) { offset -= p->len; p = p->next; }
    while (p && done < len) {
        u16_t n = p->len - offset; if (n > len - done) n = len - done;
        memcpy(out + done, (const uint8_t *)p->payload + offset, n);
        done += n; offset = 0; p = p->next;
    }
    return done;
}
err_t igmp_joingroup_netif(struct netif *n, const ip4_addr_t *ip)
{ assert(n == &iface); ++joins; a = ip4_addr1(ip); b = ip4_addr2(ip); c = ip4_addr3(ip); d = ip4_addr4(ip); return fail_join ? ERR_MEM : ERR_OK; }
err_t igmp_leavegroup_netif(struct netif *n, const ip4_addr_t *ip)
{ assert(n == &iface && ip4_addr1(ip) == 239); ++leaves; return fail_leave ? ERR_MEM : ERR_OK; }
static void handler(void *ctx, const struct odn_sacn_data *data, const ip_addr_t *ip, uint16_t port)
{ assert(ctx == &iface && ip == &ip_addr_any && port == 9999); assert(data->universe == 300 && data->value_count == 2 && data->values[1] == 55); ++received; }
static void be16(uint8_t *p, uint16_t n) { p[0] = n >> 8; p[1] = n; }
static void pdu(uint8_t *p, uint16_t n) { be16(p, 0x7000 | n); }
int main(void)
{
    assert(!odn_sacn_join(1));
    assert(!odn_sacn_udp_send(&ip_addr_any, "x", 1));
    assert(odn_sacn_udp_init(&iface, handler, &iface));
    no_buffer = true; assert(!odn_sacn_udp_send(&ip_addr_any, "x", 1)); no_buffer = false;
    send_error = true; assert(!odn_sacn_udp_send(&ip_addr_any, "x", 1)); send_error = false;
    assert(odn_sacn_udp_send(&ip_addr_any, "xyz", 3) && sent == 2 && !memcmp(senddata, "xyz", 3));
    freed = 0;
    assert(!odn_sacn_join(0) && !odn_sacn_join(64000));
    fail_join = true; assert(!odn_sacn_join(300)); fail_join = false;
    assert(odn_sacn_join(300) && joins == 2 && a == 239 && b == 255 && c == 1 && d == 44);
    assert(odn_sacn_join(300) && joins == 2);
    assert(odn_sacn_leave(300) && leaves == 0);
    fail_leave = true; assert(!odn_sacn_leave(300) && leaves == 1);
    fail_leave = false; assert(odn_sacn_leave(300) && leaves == 2 && !odn_sacn_leave(300));
    assert(odn_sacn_join(1) && odn_sacn_join(2) && odn_sacn_join(3) && odn_sacn_join(4));
    assert(!odn_sacn_join(5));
    uint8_t packet[127] = {0}; packet[1] = 16; memcpy(packet + 4, "ASC-E1.17\0\0\0", 12);
    pdu(packet + 16, 111); packet[21] = 4; pdu(packet + 38, 89); packet[43] = 2;
    packet[108] = 100; be16(packet + 113, 300); pdu(packet + 115, 12);
    packet[117] = 2; packet[118] = 0xa1; packet[122] = 1; packet[124] = 2; packet[126] = 55;
    struct pbuf q = {.payload = packet + 50, .len = 77, .tot_len = 77};
    struct pbuf p = {.next = &q, .payload = packet, .len = 50, .tot_len = 127};
    rx(rx_arg, &pcb, &p, &ip_addr_any, 9999);
    assert(received == 1 && freed == 1 && odn_sacn_stats.packets == 1);
    p.tot_len = 126; q.len = q.tot_len = 76;
    rx(rx_arg, &pcb, &p, &ip_addr_any, 9999);
    assert(received == 1 && freed == 2 && odn_sacn_stats.rejected == 1);
    puts("sACN UDP and multicast checks passed");
}
