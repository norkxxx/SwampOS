#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "net_mux.h"
#include "policy.h"
#include "vm.h"

static const uint8_t mac[]={2,1,2,3,4,5},server[]={2,6,7,8,9,10};
static const uint8_t addr[]={192,0,2,33},gateway[]={192,0,2,1};
static uint8_t frame[NET_MAX_FRAME],out[NET_MAX_FRAME];
static struct net_mux m;
static struct socket_set client[2];
static void w16(uint8_t *p,uint16_t v){p[0]=v>>8;p[1]=v;}
static void w32(uint8_t *p,uint32_t v){w16(p,v>>16);w16(p+2,v);}
static unsigned r16(const uint8_t *p){return (unsigned)p[0]*256+p[1];}
static uint8_t *ipv4(unsigned proto,unsigned payload){
    memset(frame,0,sizeof frame);
    memcpy(frame,mac,6);memcpy(frame+6,server,6);w16(frame+12,0x800);
    uint8_t *ip=frame+14;
    ip[0]=0x45;w16(ip+2,20+payload);ip[8]=64;ip[9]=proto;
    memcpy(ip+12,gateway,4);memcpy(ip+16,addr,4);w16(ip+10,net_checksum(ip,20));
    return ip+20;
}
static void dhcp(unsigned type,uint32_t xid,uint64_t now){
    uint8_t *u=ipv4(17,308),*p=u+8;
    w16(u,67);w16(u+2,68);w16(u+4,308);
    p[0]=2;p[1]=1;p[2]=6;w32(p+4,xid);
    memcpy(p+16,addr,4);memcpy(p+28,mac,6);w32(p+236,0x63825363);
    const uint8_t options[]={53,1,type,54,4,192,0,2,1,51,4,0,0,0,10,
                             1,4,255,255,255,0,3,4,192,0,2,1,255};
    memcpy(p+240,options,sizeof options);
    mux_input(&m,now,frame,342);mux_tick(&m,now);
}
static void tcp(struct lookup *s,uint32_t seq,uint32_t ack,uint16_t window,unsigned size,uint64_t now){
    uint8_t *t=ipv4(6,20+size);
    w16(t,s->remote_port);w16(t+2,s->port);w32(t+4,seq);w32(t+8,ack);
    t[12]=80;t[13]=16;w16(t+14,window);
    memset(t+20,0xab,size);w16(t+16,net_transport_checksum(frame+14,t,20+size));
    mux_input(&m,now,frame,54+size);
}
static struct app_socket *open_client(unsigned i){
    struct socket_set *c=client+i;
    c->request.peer=(struct net_target){0xc0000201,80,SWP_TCP,0};
    long fd=socket_call(c,SWP_SYS_SOCKET,SWP_TCP,0,0);
    assert(fd>0&&!socket_call(c,SWP_SYS_CONNECT,fd,0xc0000201,80));
    assert(!socket_call(c,SWP_SYS_STREAM_OPEN,fd,0,0));
    assert(mux_attach(&m,&c->descriptors[0],22,1)==0);
    return &c->descriptors[0];
}
int main(void){
    for(unsigned i=SWP_SYS_STREAM_OPEN;i<=SWP_SYS_STREAM_SHUT;i++)
        assert(policy_check(0,i,USER_STACK,1)==-1);
    assert(policy_check(CAP_NET,SWP_SYS_STREAM_READ,USER_CODE,1)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_STREAM_WRITE,USER_TOP-1,2)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_STREAM_READ,USER_STACK,4097)==-90);
    assert(!policy_check(CAP_NET,SWP_SYS_STREAM_WRITE,USER_CODE,4096));
    assert(!policy_check(CAP_NET,SWP_SYS_STREAM_READ,USER_STACK,4096));
    assert(!policy_check_mapped(CAP_NET,SWP_SYS_STREAM_READ,USER_DATA,4096,1));
    assert(policy_check_mapped(CAP_NET,SWP_SYS_STREAM_READ,USER_DATA,4096,0)==-14);
    assert(policy_check_mapped(CAP_NET,SWP_SYS_STREAM_WRITE,USER_DATA+1,4096,1)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_STREAM_WRITE,USER_CODE+1,4096)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_STREAM_READ,UINT64_MAX,4096)==-14);
    assert(policy_check(CAP_CONSOLE,SWP_SYS_WRITE,USER_STACK,257)==-14);
    mux_init(&m,mac,11);
    struct app_socket *a=open_client(0),*b=open_client(1);
    assert(m.count==2&&m.flows[0].session.port!=m.flows[1].session.port);
    assert(mux_output(&m,1,out)==342&&out[284]==1);
    dhcp(2,11,2);assert(mux_output(&m,2,out)==342&&out[284]==3);
    dhcp(5,11,3);assert(m.bound&&m.leases==1&&m.renew_at==503);
    assert(mux_output(&m,3,out)==42&&mux_output(&m,3,out)==42);
    assert(!mux_output(&m,4,out));
    struct lookup *s=&m.flows[0].session,*other=&m.flows[1].session;
    s->phase=other->phase=TCP_STREAM;
    memcpy(s->peer,server,6);memcpy(other->peer,server,6);
    s->window=5;s->sends=0;s->send_base=0xfffffffeu;s->receive_next=100;
    uint8_t data[1024]={1,2,3,4,5,6};
    assert(socket_call(client,SWP_SYS_STREAM_WRITE,(uintptr_t)data,700,a->fd)==512);
    assert(socket_call(client,SWP_SYS_STREAM_WRITE,(uintptr_t)data,1,a->fd)==-11);
    assert(mux_output(&m,5,out)==59&&!memcmp(out+54,data,5));
    tcp(s,100,4,512,0,6); /* beyond high water */
    assert(a->stream.pending==512);
    tcp(s,100,3,0,1024,7);
    assert(a->stream.sent==5&&a->stream.pending==507&&a->stream.tx[0]==6);
    assert(!b->stream.available);
    assert(socket_call(client,SWP_SYS_STREAM_WRITE,(uintptr_t)data,100,a->fd)==5);
    tcp(s,1124,3,0,1024,8);tcp(s,2148,3,0,10,9);
    assert(a->stream.available==2048&&s->receive_next==2148);
    assert(mux_output(&m,10,out)==54&&!r16(out+48));
    assert(socket_call(client,SWP_SYS_STREAM_READ,(uintptr_t)data,91,a->fd)==91);
    assert(data[90]==0xab&&mux_output(&m,11,out)==54&&r16(out+48)==91);
    tcp(s,2148,3,512,10,12);
    assert(s->receive_next==2158&&mux_output(&m,12,out)==566);
    assert(socket_call(client,SWP_SYS_STREAM_SHUT,a->fd,0,0)==0);
    assert(socket_call(client,SWP_SYS_STREAM_WRITE,(uintptr_t)data,1,a->fd)==-32);
    puts("PASS: user mappings, partial writes, sequence wrap, ACK bounds, zero receive window and reopening");
    assert(mux_output(&m,503,out)==342&&out[284]==3&&!memcmp(out+54,addr,4));
    dhcp(5,11,504);assert(m.leases==1&&m.renewing);
    dhcp(5,12,505);
    assert(m.leases==2&&s->expires==1505&&other->expires==1505);
    assert(s->receive_next==2158&&a->stream.available==1967);
    mux_drop(&m,a);socket_wipe(client);
    assert(m.count==1&&b->state==SOCK_WAIT);
    mux_tick(&m,1504);assert(m.count==1);
    assert(!mux_output(&m,1505,out)&&b->state==SOCK_ERROR&&b->error==-110);
    puts("PASS: one DHCP exchange, same-port isolation, live renewal, stale lease reply, cancel under pressure and expiry");
}
