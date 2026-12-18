#pragma once
#include "app_socket.h"
#include "network/client.h"
#include "user.h"

#define FLOW_COUNT (NET_CLIENTS*SOCKET_LIMIT)
struct net_flow {
    struct app_socket *owner;
    uint32_t fd;
    struct lookup session;
    uint64_t deadline;
};
struct net_mux {
    struct lookup lease, request;
    struct net_flow flows[FLOW_COUNT];
    uint64_t renew_at;
    unsigned count, cursor, bound, renewing;
    unsigned leases, peak;
    uint16_t port;
};
void mux_init(struct net_mux *,const uint8_t mac[6],uint32_t xid);
int mux_attach(struct net_mux *,struct app_socket *,uint32_t xid,uint64_t now);
void mux_drop(struct net_mux *,const struct app_socket *);
void mux_tick(struct net_mux *,uint64_t now);
void mux_input(struct net_mux *,uint64_t now,const uint8_t *,size_t);
size_t mux_output(struct net_mux *,uint64_t now,uint8_t *);
void mux_fail(struct net_mux *,int err);
