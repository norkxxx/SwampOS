#include "vpn_policy.h"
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
