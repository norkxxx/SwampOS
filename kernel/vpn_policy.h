#pragma once
#include <stdint.h>
#include <stddef.h>
/* The live policy has no tunnel transport until a verified backend is attached. */
enum vpn_mode {VPN_BLOCK=0,VPN_REQUIRED=1,VPN_DIRECT=2};
enum vpn_path {VPN_DROP=0,VPN_TUNNEL=1,VPN_BYPASS=2};
struct vpn_state {uint8_t tunnel_ready,kill_switch;};
enum vpn_path vpn_decide(const struct vpn_state *,enum vpn_mode,int endpoint_granted);
int vpn_selftest(void);
int vpn_locked(void);
int vpn_set_lock(int enabled);
int vpn_can_bypass(enum vpn_mode mode);

struct wall;
/* System resolver policy, independent of the per-executable route. */
enum vpn_mode vpn_dns_mode(void);
int vpn_dns_set(struct wall *endpoints,enum vpn_mode mode);
int vpn_port_permitted(uint16_t port);
int vpn_tx_permitted(const uint8_t *frame,size_t length);
