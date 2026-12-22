#include "input_forward.h"
#include "artnet.h"
#include "sacn.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned sent; static bool fail; static uint8_t last[638]; static size_t last_len;
static bool send_packet(void *ctx, enum odn_input_protocol proto, uint32_t dest, const uint8_t *data, size_t len)
{ (void)ctx; (void)proto; assert(dest); if (fail) return false; ++sent; last_len=len; memcpy(last,data,len); return true; }
int main(void)
{
    struct odn_input_forward f; uint8_t cid[16] = {0x12,0x34,0x56,0x78,0x12,0x34,0x4a,0xbc,0x8d,0xef,0x12,0x34,0x56,0x78,0x90,0xab}, frame[] = {0, 8, 9, 10};
    assert(!odn_input_forward_init(&f, ODN_INPUT_ARTNET, 32768, 0x02010203, 1000, cid, "node", send_packet, 0));
    assert(!odn_input_forward_init(&f, ODN_INPUT_SACN, 0, 0xefff0000, 1000, cid, "node", send_packet, 0));
    assert(!odn_input_forward_init(&f, ODN_INPUT_SACN, 2, 0xefff0001, 1000, cid, "node", send_packet, 0));
    uint8_t invalid_cid[16] = {1};
    assert(!odn_input_forward_init(&f, ODN_INPUT_SACN, 1, 0xefff0001, 1000, invalid_cid, "node", send_packet, 0));
    assert(odn_input_forward_init(&f, ODN_INPUT_ARTNET, 42, ODN_ARTNET_BROADCAST_DESTINATION, 1000, 0, "node", send_packet, 0));
    assert(!odn_input_forward_init(&f, ODN_INPUT_SACN, 123, ODN_ARTNET_BROADCAST_DESTINATION, 1000, cid, "node", send_packet, 0));
    assert(odn_input_forward_init(&f, ODN_INPUT_ARTNET, 42, 0x02010203, 1000, 0, "node", send_packet, 0));
    assert(odn_input_forward_frame(&f,frame,sizeof frame,0));
    struct odn_artdmx a; assert(odn_artdmx_parse(last,last_len,&a));
    assert(a.port_address==42 && a.sequence==1 && a.length==4 && a.data[3]==0);
    fail=true; assert(!odn_input_forward_frame(&f,frame,sizeof frame,1)); fail=false;
    assert(odn_input_forward_frame(&f,frame,sizeof frame,2));
    assert(odn_artdmx_parse(last,last_len,&a) && a.sequence==2);
    unsigned old=sent;odn_input_forward_service(&f,10000);assert(sent==old);
    assert(odn_input_forward_init(&f, ODN_INPUT_SACN, 123, 0xefff007b, 1000, cid, "node", send_packet, 0));
    assert(odn_input_forward_frame(&f,frame,sizeof frame,UINT32_MAX-500));
    struct odn_sacn_data s; assert(odn_sacn_parse(last,last_len,&s));
    assert(s.sequence==0 && s.options==0 && s.value_count==4 && !memcmp(s.values,frame,4));
    old=sent;odn_input_forward_service(&f,UINT32_MAX-501);assert(sent==old && f.seen_input);
    odn_input_forward_service(&f,498);assert(sent==old);
    fail=true;odn_input_forward_service(&f,499);assert(sent==old && f.terminations_left==3);
    fail=false;odn_input_forward_service(&f,598);assert(sent==old);
    odn_input_forward_service(&f,599);assert(sent==old+1 && odn_sacn_parse(last,last_len,&s) && s.options==0x40 && s.sequence==1);
    odn_input_forward_service(&f,699);odn_input_forward_service(&f,799);
    assert(sent==old+3 && f.terminations_left==0 && !f.stream_started);
    odn_input_forward_service(&f,10000);assert(sent==old+3);
    assert(odn_input_forward_frame(&f,frame,sizeof frame,10001));
    assert(odn_sacn_parse(last,last_len,&s) && s.sequence==4 && s.options==0);
    frame[0]=1;old=sent;assert(!odn_input_forward_frame(&f,frame,sizeof frame,10002) && sent==old);
    frame[0]=0; old=sent;
    fail=true; assert(!odn_input_forward_stop(&f, 10003) && sent==old);
    assert(!odn_input_forward_frame(&f,frame,sizeof frame,10004));
    fail=false; assert(!odn_input_forward_stop(&f, 10102) && sent==old);
    assert(!odn_input_forward_stop(&f, 10103) && sent==old+1);
    assert(!odn_input_forward_stop(&f, 10203) && sent==old+2);
    assert(odn_input_forward_stop(&f, 10303) && sent==old+3);
    assert(odn_input_forward_stop(&f, 10403) && sent==old+3);
    /* Stopping during an already-started loss termination must not restart it. */
    assert(odn_input_forward_init(&f, ODN_INPUT_SACN, 123, 0xefff007b, 1000, cid, "node", send_packet, 0));
    assert(odn_input_forward_frame(&f,frame,sizeof frame,10500));
    old=sent; odn_input_forward_service(&f,11500); assert(sent==old+1);
    assert(!odn_input_forward_stop(&f,11550) && sent==old+1);
    assert(!odn_input_forward_stop(&f,11600) && sent==old+2);
    assert(odn_input_forward_stop(&f,11700) && sent==old+3);
    assert(odn_input_forward_init(&f, ODN_INPUT_ARTNET, 42, 0x02010203, 1000, 0, "node", send_packet, 0));
    assert(odn_input_forward_frame(&f,frame,sizeof frame,11000));
    old=sent; assert(odn_input_forward_stop(&f,11001) && sent==old);
    puts("DMX input forwarding lifecycle checks passed");
}
