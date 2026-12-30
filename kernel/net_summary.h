#pragma once
#include <stdint.h>
#include "vpn_policy.h"

/* The UI sends integer choices only. The kernel owns all client paths. */
enum {
    NET_SETTINGS_TAB=6, NET_RULE_CLIENTS=4,
    NET_LOCK_ENABLE=1800, NET_LOCK_DISABLE,
    NET_DNS_BASE, NET_ROUTE_BASE=NET_DNS_BASE+3,
    NET_POLICY_END=NET_ROUTE_BASE+3*NET_RULE_CLIENTS
};
struct net_summary {
    uint64_t rx,tx;
    unsigned active,flows,intel,profile,blocked,locked;
    enum vpn_mode dns;
    int route[NET_RULE_CLIENTS];
};
