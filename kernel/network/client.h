#pragma once
#include "../net.h"
#include "stream.h"
#include "../../include/socket_abi.h"

enum lookup_phase { DISCOVER, REQUEST, NEIGHBOR, QUESTION, ECHO_NEIGHBOR, ECHO, TCP_SYN, TCP_STREAM, TCP_LINGER, RESOLVED, REJECTED, EXPIRED };
struct lookup {
 enum lookup_phase phase;
 struct net_endpoint local;
 uint32_t xid;
 uint16_t port, query, remote_port;
 uint8_t response[NET_REPLY_MAX];
 unsigned transaction;
 uint8_t server[4], dns[4], next_hop[4], peer[6], answer[4];
 uint8_t qname[255], mask[4], router[4], payload[64];
 size_t payload_len;
 size_t qlen;
 uint64_t expires;
 unsigned literal,tcp, ack_due, peer_fin, received_bytes, acknowledged, high_water, window;
 uint32_t send_base, receive_next;
 uint64_t close_tick;
 unsigned sends;
 uint64_t last_send;
 struct net_stream *stream;
 unsigned renewing, ping;
 uint64_t ping_tick;
};
void lookup_lease_begin(struct lookup *,const uint8_t mac[6],uint32_t,const struct lookup *);
void lookup_apply_lease(struct lookup *,const struct lookup *);
int lookup_transaction(struct lookup *,const uint8_t mac[6],uint32_t xid,
                       struct net_target,const uint8_t *,size_t);
int lookup_is_literal(const char *name);
int lookup_begin(struct lookup *,const uint8_t mac[6],uint32_t xid,const char *hostname);
/* Caller supplies a NET_MAX_FRAME buffer. The driver sends exactly the returned length. */
size_t lookup_send(struct lookup *,uint64_t tick,uint8_t *out);
void lookup_receive(struct lookup *,uint64_t tick,const uint8_t *,size_t);
