#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../kernel/app_socket.h"
#include "../kernel/policy.h"
#include "../kernel/vm.h"

static void addresses(void){
    struct net_target t;
    assert(net_target_parse("udp 10.0.2.2 4242",&t));
    assert(t.ip==0x0a000202&&t.port==4242&&t.protocol==SWP_UDP);
    assert(net_target_parse("tcp 192.0.2.1 65535",&t));
    const char *invalid[]={"","t","udp","udp 0.1.1.1 1","tcp 127.0.0.1 1",
        "tcp 224.1.2.3 7","udp 010.1.1.1 1","tcp 2.0.2.1111 7","udp 10.0.2.2 0",
        "tcp 10.0.2.2 65536","tcp 10.0.2.2 3 ","udp 1.2.3. 1","tcp 10.0.2.2 18446744073709551617"};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++)assert(!net_target_parse(invalid[i],&t));
    for(unsigned op=SWP_SYS_SOCKET;op<=SWP_SYS_NET_REQUEST;op++){
        assert(policy_check(0,op,USER_STACK,1)==-1);
        assert(policy_check(CAP_ALL^CAP_NET,op,USER_STACK,1)==-1);
    }
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_SEND,USER_CODE,64)==0);
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_SEND,USER_CODE,65)==-90);
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_SEND,USER_TOP-1,2)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_RECV,USER_CODE,1)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_RECV,USER_TOP-256,256)==0);
    assert(policy_check(CAP_NET,SWP_SYS_SOCKET_RECV,UINT64_MAX,2)==-14);
    assert(policy_check(CAP_NET,SWP_SYS_NET_REQUEST,USER_STACK,75)==-22);
    assert(policy_check_mapped(CAP_NET,SWP_SYS_NET_REQUEST,USER_DATA,76,0)==-14);
    assert(policy_check_mapped(CAP_NET,SWP_SYS_NET_REQUEST,USER_DATA,76,1)==0);
}

int main(void){
    addresses();
    struct socket_set a={0},b={0};
    struct net_target peer={0x0a000202,4242,SWP_UDP,0};
    a.request.peer=b.request.peer=peer;
    uint8_t bytes[NET_REPLY_MAX]={1,2,0,4};
    uintptr_t buf=(uintptr_t)bytes;
    assert(socket_call(&a,SWP_SYS_SOCKET,SWP_TCP,0,0)==-1);
    long fd=socket_call(&a,SWP_SYS_SOCKET,SWP_UDP,0,0);
    long other=socket_call(&b,SWP_SYS_SOCKET,SWP_UDP,0,0);
    assert(fd>0&&other>0&&fd!=other);
    assert(socket_call(&b,SWP_SYS_CONNECT,fd,peer.ip,peer.port)==-9);
    assert(socket_call(&b,SWP_SYS_CLOSE,fd,0,0)==-9);
    assert(socket_call(&a,SWP_SYS_SOCKET_SEND,buf,4,fd)==-107);
    assert(socket_call(&a,SWP_SYS_CONNECT,fd,peer.ip+1,peer.port)==-1);
    assert(socket_call(&a,SWP_SYS_CONNECT,fd,peer.ip,peer.port+65536u)==-1);
    assert(socket_call(&a,SWP_SYS_CONNECT,fd,peer.ip,peer.port)==0);
    assert(socket_call(&a,SWP_SYS_CONNECT,fd,peer.ip,peer.port)==-106);
    a.request.peer.port++;
    assert(socket_call(&a,SWP_SYS_SOCKET_SEND,buf,4,fd)==-1);
    a.request.peer=peer;
    assert(socket_call(&a,SWP_SYS_SOCKET_SEND,buf,4,fd)==4);
    assert(socket_call(&a,SWP_SYS_SOCKET_SEND,buf,4,fd)==-11);
    assert(socket_call(&a,SWP_SYS_SOCKET_RECV,buf,256,fd)==-11);
    struct app_socket *d=&a.descriptors[0];
    assert(d->state==SOCK_QUEUED&&d->tx_len==4&&!memcmp(d->tx,bytes,4));
    memset(bytes,0,sizeof bytes);
    assert(d->tx[3]==4);
    d->state=SOCK_READY;d->rx_len=256;
    for(unsigned i=0;i<256;i++)d->rx[i]=(uint8_t)i;
    assert(socket_call(&a,SWP_SYS_SOCKET_RECV,buf,255,fd)==-90);
    assert(socket_call(&b,SWP_SYS_SOCKET_RECV,buf,256,fd)==-9);
    assert(socket_call(&a,SWP_SYS_SOCKET_RECV,buf,256,fd)==256);
    for(unsigned i=0;i<256;i++)assert(bytes[i]==i);
    assert(socket_call(&a,SWP_SYS_SOCKET,SWP_UDP,0,0)>0);
    assert(socket_call(&a,SWP_SYS_SOCKET,SWP_UDP,0,0)==-24);
    assert(!socket_call(&a,SWP_SYS_CLOSE,fd,0,0));
    for(unsigned i=0;i<10000;i++){
        long fresh=socket_call(&a,SWP_SYS_SOCKET,SWP_UDP,0,0);
        assert(fresh>fd&&socket_call(&a,SWP_SYS_CLOSE,fd,0,0)==-9);
        assert(!socket_call(&a,SWP_SYS_CLOSE,fresh,0,0));
        fd=fresh;
    }
    socket_wipe(&a);
    for(size_t i=0;i<sizeof a;i++)assert(!((unsigned char *)&a)[i]);
    assert(!socket_call(&b,SWP_SYS_CLOSE,other,0,0));
    puts("PASS: socket ABI, endpoint pinning, two owners, 10000 stale handles, binary replies and wipe");
}
