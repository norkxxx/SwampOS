#include "swamp.h"

/* Build as two independent ELFs. The shell supplies the approved peer and text. */
void _start(void) {
    struct net_request request;
    uint8_t reply[NET_REPLY_MAX];
    long fd=swamp_socket(CLIENT_PROTOCOL);
    if(fd<0) swamp_exit(fd==-1?13:1);
    if(swamp_net_request(&request)!=sizeof request) swamp_exit(2);
    if(swamp_connect(fd,request.peer.ip,request.peer.port)) swamp_exit(3);
    if(swamp_socket_send(fd,request.data,request.length)!=request.length) swamp_exit(4);
    long n;
    do {
        swamp_yield();
        n=swamp_socket_recv(fd,reply,sizeof reply);
    } while(n==-11);
    if(swamp_close(fd)) swamp_exit(5);
    if(n<0) swamp_exit(6);
    /* Verify that a stale descriptor cannot be reused after a successful read. */
    if(swamp_socket_recv(fd,reply,sizeof reply)!=-9) swamp_exit(7);
    swamp_exit(0);
}
