#pragma once
#include <stdint.h>
#include "vpn_policy.h"
#include "../include/socket_abi.h"

/* The UI selects a known client by index. The kernel owns all client paths. */
enum {
    NET_SETTINGS_TAB=6, NET_RULE_CLIENTS=4,
    NET_LOCK_ENABLE=1800, NET_LOCK_DISABLE,
    NET_DNS_BASE, NET_ROUTE_BASE=NET_DNS_BASE+3,
    NET_POLICY_END=NET_ROUTE_BASE+3*NET_RULE_CLIENTS,
    NET_SAVE_PEER,NET_DROP_PEER
};
enum peer_result { PEER_DRAFT,PEER_SAVED,PEER_REMOVED,PEER_INVALID,PEER_DENIED,PEER_STALE,PEER_TOOLONG };
struct peer_editor {
    uint64_t revision;
    unsigned client,length;
    enum peer_result result;
    char address[22]; /* 15 IPv4 characters, one space, five digits and NUL */
};
struct net_summary {
    uint64_t rx,tx;
    unsigned active,flows,intel,profile,blocked,locked;
    enum vpn_mode dns;
    int route[NET_RULE_CLIENTS];
    struct net_target peer[NET_RULE_CLIENTS];
    uint64_t revision;
};

enum net_link { LINK_OFFLINE,LINK_IDLE,LINK_ONLINE,LINK_LOCKED };
static inline enum net_link net_link_state(const struct net_summary *n){
 return n->locked?LINK_LOCKED:n->active?LINK_ONLINE:
        n->profile&&!n->blocked?LINK_IDLE:LINK_OFFLINE;
}
