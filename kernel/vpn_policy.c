#include "vpn_policy.h"
#include "swampwall.h"
enum vpn_path vpn_decide(const struct vpn_state*s,enum vpn_mode m,int granted){if(!s||granted!=1||s->tunnel_ready>1||s->kill_switch>1)return VPN_DROP;switch(m){case VPN_REQUIRED:return s->tunnel_ready?VPN_TUNNEL:VPN_DROP;case VPN_DIRECT:return s->kill_switch?VPN_DROP:VPN_BYPASS;default:return VPN_DROP;}}
/* This state belongs to the kernel, never to an application. No console
 * operation can claim a tunnel exists or turn VPN_REQUIRED into direct. */
static struct vpn_state runtime;

int vpn_locked(void){return runtime.kill_switch;}
int vpn_set_lock(int enabled){
 if(enabled!=0&&enabled!=1)return 0;
 runtime.kill_switch=(uint8_t)enabled;
 return 1;
}
int vpn_can_bypass(enum vpn_mode mode){
 return vpn_decide(&runtime,mode,1)==VPN_BYPASS;
}

int vpn_selftest(void){struct vpn_state s={0,1};if(vpn_decide(&s,VPN_REQUIRED,1)!=VPN_DROP||vpn_decide(&s,VPN_DIRECT,1)!=VPN_DROP)return 0;s.tunnel_ready=1;return vpn_decide(&s,VPN_REQUIRED,1)==VPN_TUNNEL&&vpn_decide(&s,VPN_REQUIRED,0)==VPN_DROP&&vpn_decide(&s,VPN_DIRECT,1)==VPN_DROP;}


static enum vpn_mode resolver=VPN_DIRECT;

enum vpn_mode vpn_dns_mode(void){return resolver;}

/* Called by the kernel single-threaded command loop. Remove revoked endpoints
 * before another job can run, including multiple entries compacted by revoke.
 * A subsequent return to DIRECT cannot bring an old generation back. */
int vpn_dns_set(struct wall *endpoints,enum vpn_mode mode){
 if(!endpoints||endpoints->count>WALL_MAX||
    (mode!=VPN_BLOCK&&mode!=VPN_REQUIRED&&mode!=VPN_DIRECT))return 0;
 if(mode!=VPN_DIRECT&&!wall_revoke_port(endpoints,53))return 0;
 resolver=mode;
 return 1;
}

/* The device lock is separate so grants can still be prepared offline. */
int vpn_port_permitted(uint16_t port){
 return port&&(port!=53||resolver==VPN_DIRECT);
}

static uint16_t be16(const uint8_t *p){return ((uint16_t)p[0]<<8)|p[1];}

/* Last check before either NIC is given the frame. In restricted mode the
 * current stack emits plain Ethernet ARP, ICMP, UDP and TCP over IPv4 only.
 * Never assume a fragment or an unknown encapsulation carries a safe port. */
int vpn_tx_permitted(const uint8_t *frame,size_t length){
 if(vpn_locked()||!frame||length<14)return 0;
 if(resolver==VPN_DIRECT)return 1;
 const uint16_t type=be16(frame+12);
 if(type==0x0806)return length>=42;
 if(type!=0x0800||length<34)return 0;
 const uint8_t *ip=frame+14;
 const size_t header=(ip[0]&15)*4u,total=be16(ip+2);
 if((ip[0]>>4)!=4||header<20||total<header||total>length-14||
    (be16(ip+6)&0xbfff))return 0;
 size_t payload=total-header;
 if(ip[9]==1)return payload>=8;
 if(!((ip[9]==17&&payload>=8)||(ip[9]==6&&payload>=20)))return 0;
 return vpn_port_permitted(be16(ip+header+2));
}
