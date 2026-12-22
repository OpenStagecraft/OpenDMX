#include "artnet_udp.h"
#include <lwip/pbuf.h>
#include <lwip/udp.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
const ip_addr_t ip_addr_any = {0};
static struct udp_pcb fake_pcb;
static udp_recv_fn rx;
static void *rx_arg;
static bool no_pcb, bind_error, no_buffer, send_error;
static unsigned removed, freed, dmx_count, poll_count;
static uint8_t first, last;
static struct pbuf sendbuf;
static uint8_t senddata[512];
static unsigned sent;
struct udp_pcb *udp_new(void) { return no_pcb ? NULL : &fake_pcb; }
void udp_remove(struct udp_pcb *p) { assert(p == &fake_pcb); ++removed; }
err_t udp_bind(struct udp_pcb *p, const ip_addr_t *addr, u16_t port)
{ assert(p == &fake_pcb && addr == IP_ADDR_ANY && port == 6454); return bind_error ? ERR_USE : ERR_OK; }
void udp_recv(struct udp_pcb *p, udp_recv_fn fn, void *arg)
{ assert(p == &fake_pcb); rx = fn; rx_arg = arg; }
u8_t pbuf_free(struct pbuf *p) { assert(p); ++freed; return 1; }
struct pbuf *pbuf_alloc(pbuf_layer layer, u16_t n, pbuf_type type)
{ assert(layer == PBUF_TRANSPORT && type == PBUF_RAM && n <= sizeof senddata); if (no_buffer) return NULL; sendbuf.payload = senddata; sendbuf.len = sendbuf.tot_len = n; return &sendbuf; }
err_t pbuf_take(struct pbuf *p, const void *src, u16_t n)
{ assert(p == &sendbuf && n == p->len); memcpy(senddata, src, n); return ERR_OK; }
err_t udp_sendto(struct udp_pcb *pcb, struct pbuf *p, const ip_addr_t *dst, u16_t port)
{ assert(pcb == &fake_pcb && p == &sendbuf && dst == &ip_addr_any && port == 6454); ++sent; return send_error ? ERR_RTE : ERR_OK; }
u16_t pbuf_copy_partial(const struct pbuf *p, void *dst, u16_t len, u16_t offset)
{
    uint8_t *out = dst; u16_t done = 0;
    while (p && offset >= p->len) { offset -= p->len; p = p->next; }
    while (p && done < len) {
        u16_t n = p->len - offset;
        if (n > len - done) n = len - done;
        memcpy(out + done, (const uint8_t *)p->payload + offset, n);
        done += n; offset = 0; p = p->next;
    }
    return done;
}
static void dmx(void *ctx, const struct odn_artdmx *frame, const ip_addr_t *ip, uint16_t port)
{
    assert(ctx == &fake_pcb && ip == &ip_addr_any && port == 5555);
    assert(frame->port_address == 0x1234 && frame->length == 512);
    first = frame->data[0]; last = frame->data[511]; ++dmx_count;
}
static void poll(void *ctx, const struct odn_artpoll *p, const ip_addr_t *ip, uint16_t port)
{ assert(ctx == &fake_pcb && ip == &ip_addr_any && port == 5555 && p->flags == 0x20); ++poll_count; }
static void deliver(struct pbuf *p) { assert(rx); rx(rx_arg, &fake_pcb, p, &ip_addr_any, 5555); }
int main(void)
{
    struct odn_artnet_udp_handlers h = {dmx, poll, &fake_pcb};
    no_pcb = true; assert(!odn_artnet_udp_init(&h));
    no_pcb = false; bind_error = true; assert(!odn_artnet_udp_init(&h) && removed == 1);
    bind_error = false; assert(odn_artnet_udp_init(&h));
    assert((fake_pcb.so_options & SOF_BROADCAST) != 0);
    assert(!odn_artnet_udp_init(&h) && odn_artnet_stats.bind_failures == 2);
    uint8_t data[535] = {'A','r','t','-','N','e','t',0,0,0x50,0,14,1,0,0x34,0x12,2,0};
    data[18] = 7; data[529] = 99;
    struct pbuf b = {.payload = data + 11, .len = sizeof data - 11, .tot_len = sizeof data - 11};
    struct pbuf a = {.next = &b, .payload = data, .len = 11, .tot_len = sizeof data};
    deliver(&a);
    assert(dmx_count == 1 && first == 7 && last == 99 && freed == 1);
    a.tot_len = 529; b.len = 518; b.tot_len = 518; deliver(&a);
    assert(dmx_count == 1 && odn_artnet_stats.rejected_packets == 1 && freed == 2);
    uint8_t poll_data[] = {'A','r','t','-','N','e','t',0,0,0x20,0,14,0x20,0};
    struct pbuf p = {.payload = poll_data, .len = sizeof poll_data, .tot_len = sizeof poll_data};
    deliver(&p); assert(poll_count == 1 && odn_artnet_stats.poll_packets == 1 && freed == 3);
    uint8_t poll_reply[207] = {'A','r','t','-','N','e','t',0,0,0x21};
    struct pbuf reply = {.payload = poll_reply, .len = sizeof poll_reply, .tot_len = sizeof poll_reply};
    unsigned rejected = odn_artnet_stats.rejected_packets, before_free = freed;
    deliver(&reply); assert(odn_artnet_stats.rejected_packets == rejected && freed == before_free + 1);
    reply.len = reply.tot_len = 206; deliver(&reply);
    assert(odn_artnet_stats.rejected_packets == rejected + 1 && freed == before_free + 2);
    odn_artnet_udp_set_handlers(NULL); deliver(&p);
    assert(poll_count == 1 && odn_artnet_stats.poll_packets == 2 && freed == 6);
    assert(odn_artnet_udp_send(&ip_addr_any, poll_data, sizeof poll_data));
    assert(sent == 1 && freed == 7 && !memcmp(senddata, poll_data, sizeof poll_data));
    send_error = true; assert(!odn_artnet_udp_send(&ip_addr_any, poll_data, sizeof poll_data));
    assert(sent == 2 && freed == 8);
    no_buffer = true; assert(!odn_artnet_udp_send(&ip_addr_any, poll_data, sizeof poll_data));
    assert(sent == 2 && freed == 8);
    puts("Art-Net UDP checks passed");
}
