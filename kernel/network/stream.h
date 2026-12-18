#pragma once
#include <stddef.h>
#include <stdint.h>

/* Process-owned, copied by the kernel only. TX includes unacknowledged bytes. */
struct net_stream {
    uint8_t tx[512], rx[2048];
    size_t pending, available;
    unsigned enabled, shutdown, eof, fin_acked, update;
    unsigned wait_read, wait_write;
    uint64_t sent, received;
};
