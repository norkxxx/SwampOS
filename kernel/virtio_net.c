#include "virtio_net.h"
#include "vring.h"
#include "net_mux.h"
#include "e1000.h"
#include "vpn_policy.h"
static int intel, vbox_enabled;
static uint32_t em_bar;
static uint64_t bytes_rx,bytes_tx;
static unsigned blocked;
static int profile=-1;
static uint8_t em_frame[NET_MAX_FRAME];
static struct net_mux mux;
/* Keep the address obtained by ipconfig across device shutdown. No user
 * payload, grants, or packet cursors enter this cache. Expire at half-life. */
static struct lookup configured;
static uint64_t refresh_at;
static int configured_intel;
static unsigned last_peak, last_leases;
#include "net.h"
#include "network/client.h"
#include "pci.h"
#include "core.h"
#include "fwcfg.h"
#include "../include/qemu_flag.h"
#include "bootinfo.h"
/* Transitional VirtIO or virtual 82540EM, trusted emulator only. No hotplug/SMP.
 * The shell owns a finite session or the socket scheduler shares the NIC. */
#define HDR 10u
#define BUF 1536u
#define RX_BUFFERS 256u
static _Alignas(4096) uint8_t rx_ring[VQ_BYTES],tx_ring[VQ_BYTES];
static _Alignas(16) uint8_t rx_buf[RX_BUFFERS][BUF],tx_buf[BUF];
static struct vq rx,tx;
static struct pci_function dev;
static uint16_t io,oldcmd;
static int found,active,busy,reset_failed;
static struct net_endpoint ep;
static struct net_stats stats;
extern void console_write(const char *,size_t);
extern void console_number(uint64_t);
static void say(const char*s){size_t n=0;while(s[n])n++;console_write(s,n);}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static uint8_t in8(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static uint16_t in16(uint16_t p){uint16_t v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static uint32_t in32(uint16_t p){uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static void out8(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p):"memory");}
static void out16(uint16_t p,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p):"memory");}
static void out32(uint16_t p,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p):"memory");}
static void cmd(uint16_t v){uint64_t f;__asm__ volatile("pushfq; pop %0; cli":"=r"(f)::"memory");out32(0xcf8,0x80000004u|((uint32_t)dev.bus<<16)|((uint32_t)dev.device<<11)|((uint32_t)dev.function<<8));out16(0xcfc,v);if(f&(1ull<<9))__asm__ volatile("sti":::"memory");}
static int visit(void *ctx,const struct pci_function *p){
 (void)ctx;
 if(p->class_code!=2||p->subclass)return 1;
 int is_intel=p->vendor==0x8086&&p->product==0x100e;
 if(vbox_enabled&&!is_intel)return 1;
 if(!is_intel&&(p->vendor!=0x1af4||p->product!=0x1000))return 1;
 if(is_intel){
  uint32_t bar=pci_config_read(0,p->bus,p->device,p->function,0x10);
  if(!bar||(bar&0x1ffff))return 1;
  dev=*p;em_bar=bar;found=1;intel=1;return 0;
 }
 {
  uint32_t b=pci_config_read(0,p->bus,p->device,p->function,0x10);
  if(!(b&1)||(b&~3u)<0x100||(b&~3u)>0xffc0)return 1;
  dev=*p;io=(uint16_t)(b&~3u);found=1;intel=0;
  return 0;
 }
}
static int vbox_guest(void *ctx,const struct pci_function *p){
 if(p->vendor==0x80ee&&p->product==0xcafe){*(int *)ctx=1;return 0;}
 return 1;
}
static void stop(void){
 if(!active)return;
 if(intel)em_disable();
 else{
  out8(io+18,0);
  for(unsigned i=0;i<100000&&in8(io+18);i++)__asm__ volatile("pause");
  if(in8(io+18))reset_failed=1;
 }
 cmd(oldcmd&~4u);
 if(pci_config_read(0,dev.bus,dev.device,dev.function,4)&4)reset_failed=1;
 active=0;busy=0;
}
static int setup(struct vq*q,uint16_t i,uint8_t*b){out16(io+14,i);uint16_t n=in16(io+12);if(in32(io+8)||!vq_init(q,b,n))return 0;out32(io+8,(uint32_t)((uintptr_t)b>>12));return in32(io+8)==(uint32_t)((uintptr_t)b>>12);}
static unsigned network_profile(void){
 if(profile<0){
  int live=boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1;
  profile=qemu_hypervisor()&&(!live||q35_live_option("opt/swamp/netlab"));
 }
 return vbox_enabled?2:(unsigned)profile;
}
struct net_summary net_snapshot(void){
 return (struct net_summary){.rx=bytes_rx,.tx=bytes_tx,.active=active,.flows=mux.count,
    .intel=intel,.profile=network_profile(),.blocked=blocked,.locked=(unsigned)vpn_locked(),
    .dns=vpn_dns_mode(),.route={-1,-1,-1,-1}};
}
int net_toggle(int enable){
 if(!enable){
  blocked=1;refresh_at=0;
  if(mux.count)mux_fail(&mux,-100);
  net_device_poll();
  vbox_enabled=0;
  return 1;
 }
 if(vpn_locked())return 0;
 if(!network_profile()){
  int guest=0;
  if(boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1)
   pci_scan(pci_config_read,0,vbox_guest,&guest);
  if(!guest)return 0;
  vbox_enabled=1;
 }
 blocked=0;return 1;
}
static int start(void){
 if(vpn_locked()||active||blocked||reset_failed||(!vbox_enabled&&!qemu_hypervisor()))return 0;
 if(!vbox_enabled&&boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1&&
    !q35_live_option("opt/swamp/netlab")){say("Network Live profile disabled.\n");return 0;}
 found=0;pci_scan(pci_config_read,0,visit,0);
 if(!found){say("Network PCI BAR unavailable.\n");return 0;}
 oldcmd=(uint16_t)pci_config_read(0,dev.bus,dev.device,dev.function,4);
 if(oldcmd&4){say("NIC already owns DMA.\n");return 0;}
 cmd((oldcmd|(intel?2:1)|0x400)&~4u);
 if(intel){
  if(!em_prepare(em_bar,ep.mac)){cmd(oldcmd);say("82540EM unavailable.\n");return 0;}
  ep.ip[0]=192;ep.ip[1]=0;ep.ip[2]=2;ep.ip[3]=1;
  stats=(struct net_stats){0};busy=0;active=1;
  cmd(oldcmd|2|4|0x400);em_enable();return 1;
 }
 active=1;out8(io+18,0);if(in8(io+18))goto fail;out8(io+18,1);out8(io+18,3);if(!(in32(io)&(1u<<5)))goto fail;out32(io+4,1u<<5);/* MAC only, no mergeable RX, offload, event idx or MSI-X. */
 for(unsigned i=0;i<6;i++){ep.mac[i]=in8(io+20+i);}
 unsigned nz=0;for(unsigned i=0;i<6;i++)nz|=ep.mac[i];if(!nz||(ep.mac[0]&1))goto fail;
 ep.ip[0]=192;ep.ip[1]=0;ep.ip[2]=2;ep.ip[3]=1;
 if(!setup(&rx,0,rx_ring)||!setup(&tx,1,tx_ring))goto fail;
 for(uint16_t i=0;i<rx.n && i<RX_BUFFERS;i++){vq_desc_set(&rx,i,(uintptr_t)rx_buf[i],BUF,2);if(!vq_submit(&rx,i))goto fail;}stats=(struct net_stats){0};busy=0;
 cmd(oldcmd|1|4|0x400);out8(io+18,7);if(in8(io+18)!=7)goto fail;out16(io+16,0);return 1;
 fail:stop();return 0;}
static int transmit(size_t n){
 if(n>BUF-HDR||!vpn_tx_permitted(tx_buf+HDR,n))return 0;
 for(unsigned i=0;i<HDR;i++)tx_buf[i]=0;
 while(n<60)tx_buf[HDR+n++]=0;
 if(intel){busy=em_transmit(tx_buf+HDR,n);if(busy)bytes_tx+=n;return busy;}
 vq_desc_set(&tx,0,(uintptr_t)tx_buf,(uint32_t)(n+HDR),0);
 if(!vq_submit(&tx,0))return 0;
 bytes_tx+=n;busy=1;out16(io+16,1);return 1;
}
static int poll(struct lookup *session){
 struct vq_used u={0};
 int rc=intel?em_complete():vq_pop(&tx,&u);
 if(rc<0||(rc&&(!busy||u.id||u.len)))return 0;
 if(rc)busy=0;
 rc=intel?em_receive(em_frame,sizeof em_frame):vq_pop(&rx,&u);
 if(rc<0)return 0;
 if(rc){
  if(!intel&&(u.id>=RX_BUFFERS||u.len>BUF||u.len<HDR))return 0;
  uint8_t *b=rx_buf[u.id],*frame=intel?em_frame:b+HDR;
  size_t len=intel?(size_t)rc:u.len-HDR,n=0;
  if(intel||(!b[0]&&!b[1])){
   bytes_rx+=len;
   if(mux.count){
    mux_input(&mux,ticks(),frame,len);
    if(!busy&&mux.bound&&mux.count&&len>=14&&frame[12]==8&&frame[13]==6)
     n=net_receive(&mux.lease.local,frame,len,tx_buf+HDR,BUF-HDR,&stats);
   }else if(session){
    lookup_receive(session,ticks(),frame,len);
    if(!busy&&session->phase>=NEIGHBOR&&session->phase<RESOLVED&&len>=14&&
       frame[12]==8&&frame[13]==6&&ticks()<session->expires)
     n=net_receive(&session->local,frame,len,tx_buf+HDR,BUF-HDR,&stats);
   }else if(!busy)n=net_receive(&ep,frame,len,tx_buf+HDR,BUF-HDR,&stats);
  }
  if(n&&!transmit(n))return 0;
  if(!intel){
   if(!vq_submit(&rx,(uint16_t)u.id))return 0;
   out16(io+16,0);
  }
 }
 if(mux.count&&!busy){
  size_t n=mux_output(&mux,ticks(),tx_buf+HDR);
  if(n&&!transmit(n))return 0;
 }else if(session&&!busy){
  size_t n=lookup_send(session,ticks(),tx_buf+HDR);
  if(n&&!transmit(n))return 0;
 }
 return 1;
}

static uint32_t serial;
static uint32_t next_xid(void){
 return (uint32_t)ticks()+(++serial)*2654435761u;
}

static int use_config(void){
 if(!refresh_at||ticks()>=refresh_at||intel!=configured_intel)return 0;
 for(unsigned i=0;i<6;i++)if(configured.local.mac[i]!=ep.mac[i])return 0;
 return 1;
}
static void close_idle(void){
 if(mux.count||!active)return;
 last_peak=mux.peak;last_leases=mux.leases;
 stop();
 volatile uint8_t *p=(void *)&mux;
 for(size_t i=0;i<sizeof mux;i++)p[i]=0;
}

void net_device_cancel(struct app_socket *d){
 mux_drop(&mux,d);
 close_idle();
}

int net_device_begin(struct app_socket *d){
 if(vpn_locked()||!d||!vpn_port_permitted(d->peer.port))return -13;
 if(!mux.count){
  if(!start())return -19;
  mux_init(&mux,ep.mac,next_xid());
  if(use_config()){
   mux.lease=configured;mux.bound=1;mux.leases=1;
   mux.renew_at=refresh_at;
  }
 }
 int rc=mux_attach(&mux,d,next_xid(),ticks());
 close_idle();
 return rc;
}

void net_device_poll(void){
 if(!mux.count){close_idle();return;}
 if(vpn_locked()){mux_fail(&mux,-13);close_idle();return;}
 mux_tick(&mux,ticks());
 if(mux.count&&(!active||!poll(0)))mux_fail(&mux,-5);
 close_idle();
}

void net_device_status(void){
 say(!found?"idle ":intel?"82540EM ":"VirtIO ");say("flows=");console_number(mux.count);
 say(" peak=");console_number(mux.count?mux.peak:last_peak);
 say(" leases=");console_number(mux.count?mux.leases:last_leases);
 say(" rx=");console_number(bytes_rx);say(" tx=");console_number(bytes_tx);
 say("\n");
}

static void print_ip(const uint8_t ip[4]){
 for(unsigned i=0;i<4;i++){if(i)say(".");console_number(ip[i]);}
}
static void print_config(const struct lookup *l){
 say(intel?"82540EM IPv4 ":"VirtIO IPv4 ");print_ip(l->local.ip);
 say(" mask ");print_ip(l->mask);say(" gateway ");print_ip(l->router);
 say(" DNS ");print_ip(l->dns);say("\n");
}
static void lookup_command(const char *arg,int mode){
 int echo=mode==1||mode==2;
 if(mode==4&&mux.bound){print_config(&mux.lease);return;}
 char name[254];size_t n=0;
 while(arg[n]&&arg[n]!=' '&&n+1<sizeof name){name[n]=arg[n];n++;}
 name[n]=0;
 const char *payload=arg+n;
 if(echo&&*payload==' ')payload++;
 size_t length=0;
 while(payload[length]&&length<65)length++;
 if((echo&&(!length||length>64||arg[n]!=' '))||(!echo&&arg[n])){
  say("Usage: net-resolve HOST, net-echo HOST TEXT or net-tcp HOST TEXT (1-64 bytes)\n");return;
 }
 /* Use the same IPv4 parser as lookup_begin. Do not open a device, send
  * DHCP, or learn a neighbour for a denied name. DHCP alone is independent. */
 if(!vpn_locked()&&mode!=4&&!vpn_port_permitted(53)&&!lookup_is_literal(name)){
  say("DNS blocked by policy.\n");return;
 }
 struct lookup session;
 if(!start()){say("NETLAB_UNAVAILABLE\n");return;}
 uint32_t xid=next_xid();
 if(mode==4)lookup_lease_begin(&session,ep.mac,xid,0);
 else if(!lookup_begin(&session,ep.mac,xid,name)){
  stop();say("Invalid host name.\n");return;
 }
 session.tcp=mode==2;session.ping=mode==3;session.payload_len=length;
 if(mode!=4&&session.literal&&use_config())lookup_apply_lease(&session,&configured);
 for(size_t i=0;i<length;i++)session.payload[i]=(uint8_t)payload[i];
 uint64_t begin=ticks();
 int ok=1;
 while(session.phase<RESOLVED&&ticks()-begin<2000){
  if(!poll(&session)){ok=0;break;}
  __asm__ volatile("pause");
 }
 stop();
 if(!ok||reset_failed)say("NET_DEVICE_ERROR\n");
 else if(session.phase==RESOLVED){
  if(mode==4){
   uint64_t now=ticks();
   if(now<session.expires){
    configured=session;configured_intel=intel;
    refresh_at=now+(session.expires-now)/2;
   }
   print_config(&session);return;
  }
  if(mode==3){
   say("ICMP reply from ");print_ip(session.answer);say(" ticks=");
   console_number(ticks()-session.ping_tick);say("\n");return;
  }
  say("Lease ");print_ip(session.local.ip);say(" DNS ");print_ip(session.dns);
  say(" resolved ");say(name);say(" = ");print_ip(session.answer);
  if(echo){say(mode==2?" TCP echo: ":" UDP echo: ");say(payload);}say("\n");
 }else say(session.phase==REJECTED?"Network request rejected.\n":"Network request timed out.\n");
}
int netlab_command(const char*s){const char *resolve="net-resolve ",*echo="net-echo ";
 if(vpn_locked()&&(eq(s,"net-on")||eq(s,"net-vbox on"))){
  say("VPN lock blocks direct networking.\n");return 1;
 }
 if(eq(s,"net-off")||eq(s,"net-on")){
  say(net_toggle(eq(s,"net-on"))?(blocked?"Network stopped.\n":"Network enabled.\n"):"No authorized VM profile.\n");
  return 1;
 }
 if(eq(s,"net-vbox on")||eq(s,"net-vbox off")){
  if(active){say("Stop network clients first.\n");return 1;}
  if(eq(s,"net-vbox off")){vbox_enabled=0;refresh_at=0;say("VirtualBox network disabled.\n");return 1;}
  int guest=0;
  if(boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1)
   pci_scan(pci_config_read,0,vbox_guest,&guest);
  if(!guest){say("VirtualBox Live profile unavailable.\n");return 1;}
  blocked=0;vbox_enabled=1;say("VirtualBox 82540EM profile enabled for this boot.\n");return 1;
 }
 if(eq(s,"ipconfig")){lookup_command("",4);return 1;}
 const char *names[]={"nslookup ","ping "};
 for(unsigned k=0;k<2;k++){
  unsigned j=0;while(names[k][j]&&names[k][j]==s[j])j++;
  if(!names[k][j]){lookup_command(s+j,k?3:0);return 1;}
 }
 const char *tcp="net-tcp ";
 unsigned prefix=0;while(tcp[prefix]&&s[prefix]==tcp[prefix])prefix++;
 if(!tcp[prefix]){lookup_command(s+prefix,2);return 1;}
 unsigned i=0;while(resolve[i]&&s[i]==resolve[i])i++;
 if(!resolve[i]){lookup_command(s+i,0);return 1;}
 i=0;while(echo[i]&&s[i]==echo[i])i++;
 if(!echo[i]){lookup_command(s+i,1);return 1;}
 if(!eq(s,"netlab"))return 0;
 if(!start()){say("NETLAB_UNAVAILABLE\n");return 1;}say("NETLAB_READY 192.0.2.1 (10s trusted VM only)\n");uint64_t t=ticks();int ok=1;for(unsigned long i=0;i<50000000ul&&ticks()-t<1000;i++){if(!poll(0)){ok=0;break;}__asm__ volatile("pause");}stop();say(ok?"NETLAB_STOP replies=":"NETLAB_DEVICE_ERROR replies=");console_number(stats.replies);say("\n");return 1;}
