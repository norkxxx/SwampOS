#pragma once
#include <stddef.h>
#include "network/stream.h"
#include <stdint.h>
#include "../include/socket_abi.h"

/* One table belongs to exactly one resumable process. Only the kernel polls NICs. */
#define SOCKET_LIMIT 2u
enum socket_state { SOCK_FREE, SOCK_OPEN, SOCK_BOUND, SOCK_QUEUED, SOCK_WAIT, SOCK_READY, SOCK_ERROR };
struct app_socket {
    uint32_t fd;
    enum socket_state state;
    int error;
    struct net_target peer;
    uint8_t tx[NET_REQUEST_MAX], rx[NET_REPLY_MAX];
    size_t tx_len, rx_len;
    struct net_stream stream;
};
struct socket_set {
    struct net_request request;
    struct app_socket descriptors[SOCKET_LIMIT];
    uint8_t last_reply[NET_REPLY_MAX];
    size_t last_len;
    unsigned delivered;
    uint64_t stream_bytes;
    struct http_capture *capture;
    int last_error;
};
int net_target_valid(struct net_target);
int net_target_equal(struct net_target, struct net_target);
int net_target_parse(const char *, struct net_target *);
long socket_call(struct socket_set *, uint64_t op, uint64_t a, uint64_t b, uint64_t c);
void socket_wipe(struct socket_set *);
