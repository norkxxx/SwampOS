#pragma once
#include <stdint.h>

#define NET_REQUEST_MAX 64u
#define NET_REPLY_MAX 256u
#define SWP_TCP 6u
#define SWP_UDP 17u
#define SWP_SYS_SOCKET 12u
#define SWP_SYS_CONNECT 13u
#define SWP_SYS_SOCKET_SEND 14u
#define SWP_SYS_SOCKET_RECV 15u
#define SWP_SYS_CLOSE 16u
#define SWP_SYS_NET_REQUEST 17u
#define SWP_SYS_STREAM_OPEN 18u
#define SWP_SYS_STREAM_WRITE 19u
#define SWP_SYS_STREAM_READ 20u
#define SWP_SYS_STREAM_SHUT 21u
#define STREAM_IO_MAX 4096u

/* IPv4 is a numeric value, e.g. 10.0.2.2 = 0x0a000202. Port is host order. */
struct net_target { uint32_t ip; uint16_t port; uint8_t protocol, reserved; };
struct net_request {
    struct net_target peer;
    uint32_t length;
    uint8_t data[NET_REQUEST_MAX];
};
_Static_assert(sizeof(struct net_request)==76, "network launch ABI");
