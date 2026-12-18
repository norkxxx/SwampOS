#pragma once
#include <stdint.h>
struct net_summary {
    uint64_t rx,tx;
    unsigned active, flows, intel, profile, blocked, locked;
};
