#include "virtio_net.h"
#include "vring.h"
#include "net.h"
#include "network/client.h"
#include "pci.h"
#include "core.h"
#include "fwcfg.h"
#include "../include/qemu_flag.h"
#include "bootinfo.h"
/* Transitional legacy virtio PCI, trusted emulator only. No IOMMU; no hotplug/SMP.
 * The shell and the socket scheduler share one exclusive, finite session. */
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
static int visit(void*c,const struct pci_function*p){(void)c;if(p->vendor==0x1af4&&p->product==0x1000&&p->class_code==2){uint32_t b=pci_config_read(0,p->bus,p->device,p->function,0x10);if((b&1)&&(b&~3u)>=0x100&&(b&~3u)<=0xffc0){dev=*p;io=(uint16_t)(b&~3u);found=1;return 0;}}return 1;}
static void stop(void){if(!active)return;out8(io+18,0);for(unsigned i=0;i<100000&&in8(io+18);i++)__asm__ volatile("pause");if(in8(io+18))reset_failed=1;cmd(oldcmd&~4u);active=0;busy=0;}
static int setup(struct vq*q,uint16_t i,uint8_t*b){out16(io+14,i);uint16_t n=in16(io+12);if(in32(io+8)||!vq_init(q,b,n))return 0;out32(io+8,(uint32_t)((uintptr_t)b>>12));return in32(io+8)==(uint32_t)((uintptr_t)b>>12);}
static int start(void){if(active||reset_failed||!qemu_hypervisor())return 0;
 if(boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1&&
    !q35_live_option("opt/swamp/netlab")){say("Network Live profile disabled.\n");return 0;}
 found=0;pci_scan(pci_config_read,0,visit,0);if(!found){say("Legacy VirtIO network BAR unavailable.\n");return 0;}oldcmd=(uint16_t)pci_config_read(0,dev.bus,dev.device,dev.function,4);/* Do not take over a device already bus-mastering. */if(oldcmd&4){say("NIC already owns DMA.\n");return 0;}cmd((oldcmd|1|0x400)&~4u);active=1;out8(io+18,0);if(in8(io+18))goto fail;out8(io+18,1);out8(io+18,3);if(!(in32(io)&(1u<<5)))goto fail;out32(io+4,1u<<5);/* MAC only, no mergeable RX, offload, event idx or MSI-X. */
 for(unsigned i=0;i<6;i++){ep.mac[i]=in8(io+20+i);}
 unsigned nz=0;for(unsigned i=0;i<6;i++)nz|=ep.mac[i];if(!nz||(ep.mac[0]&1))goto fail;
 ep.ip[0]=192;ep.ip[1]=0;ep.ip[2]=2;ep.ip[3]=1;
 if(!setup(&rx,0,rx_ring)||!setup(&tx,1,tx_ring))goto fail;
 for(uint16_t i=0;i<rx.n && i<RX_BUFFERS;i++){vq_desc_set(&rx,i,(uintptr_t)rx_buf[i],BUF,2);if(!vq_submit(&rx,i))goto fail;}stats=(struct net_stats){0};busy=0;
 cmd(oldcmd|1|4|0x400);out8(io+18,7);if(in8(io+18)!=7)goto fail;out16(io+16,0);return 1;
 fail:stop();return 0;}
static int transmit(size_t n){
 for(unsigned i=0;i<HDR;i++)tx_buf[i]=0;
 while(n<60)tx_buf[HDR+n++]=0;
 vq_desc_set(&tx,0,(uintptr_t)tx_buf,(uint32_t)(n+HDR),0);
 if(!vq_submit(&tx,0))return 0;
 busy=1;out16(io+16,1);return 1;
}
static int poll(struct lookup *session){
 struct vq_used u;
 int rc=vq_pop(&tx,&u);
 if(rc<0||(rc&&(!busy||u.id||u.len)))return 0;
 if(rc)busy=0;
 rc=vq_pop(&rx,&u);
 if(rc<0)return 0;
 if(rc){
  if(u.id>=RX_BUFFERS||u.len>BUF||u.len<HDR)return 0;
  uint8_t *b=rx_buf[u.id],*frame=b+HDR;
  size_t len=u.len-HDR,n=0;
  if(!b[0]&&!b[1]){
   if(session){
    lookup_receive(session,ticks(),frame,len);
    if(!busy&&session->phase>=NEIGHBOR&&session->phase<RESOLVED&&len>=14&&
       frame[12]==8&&frame[13]==6&&ticks()<session->expires)
     n=net_receive(&session->local,frame,len,tx_buf+HDR,BUF-HDR,&stats);
   }else if(!busy)n=net_receive(&ep,frame,len,tx_buf+HDR,BUF-HDR,&stats);
  }
  if(n&&!transmit(n))return 0;
  if(!vq_submit(&rx,(uint16_t)u.id))return 0;
  out16(io+16,0);
 }
 if(session&&!busy){
  size_t n=lookup_send(session,ticks(),tx_buf+HDR);
  if(n&&!transmit(n))return 0;
 }
 return 1;
}

static struct lookup transaction;
static uint64_t deadline;
static uint32_t serial;
static uint32_t next_xid(void){
 return (uint32_t)ticks()+(++serial)*2654435761u;
}

void net_device_cancel(void){
 stop();
 volatile uint8_t *p=(void *)&transaction;
 for(size_t i=0;i<sizeof transaction;i++)p[i]=0;
}

int net_device_begin(const struct app_socket *d){
 if(!start())return -19;
 if(!lookup_transaction(&transaction,ep.mac,next_xid(),d->peer,d->tx,d->tx_len)){
  net_device_cancel();return -22;
 }
 deadline=ticks()+2000;
 return 0;
}

/* Return zero while waiting, one for a complete reply, or a negative errno. */
int net_device_poll(struct app_socket *d){
 int rc=0;
 if(!active||!poll(&transaction))rc=-5;
 else if(transaction.phase==RESOLVED){
  d->rx_len=transaction.received_bytes;
  for(size_t i=0;i<d->rx_len;i++)d->rx[i]=transaction.response[i];
  rc=1;
 }else if(transaction.phase==REJECTED)rc=-104;
 else if(transaction.phase==EXPIRED||ticks()>=deadline)rc=-110;
 if(!rc)return 0;
 net_device_cancel();
 return reset_failed?-5:rc;
}

static void print_ip(const uint8_t ip[4]){
 for(unsigned i=0;i<4;i++){if(i)say(".");console_number(ip[i]);}
}
static void lookup_command(const char *arg,int echo){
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
 struct lookup session;
 if(!start()){say("NETLAB_UNAVAILABLE\n");return;}
 uint32_t xid=next_xid();
 if(!lookup_begin(&session,ep.mac,xid,name)){
  stop();say("Invalid host name.\n");return;
 }
 session.tcp=echo==2;session.payload_len=length;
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
  say("Lease ");print_ip(session.local.ip);say(" DNS ");print_ip(session.dns);
  say(" resolved ");say(name);say(" = ");print_ip(session.answer);
  if(echo){say(echo==2?" TCP echo: ":" UDP echo: ");say(payload);}say("\n");
 }else say(session.phase==REJECTED?"Network request rejected.\n":"Network request timed out.\n");
}
int netlab_command(const char*s){const char *resolve="net-resolve ",*echo="net-echo ";
 const char *tcp="net-tcp ";
 unsigned prefix=0;while(tcp[prefix]&&s[prefix]==tcp[prefix])prefix++;
 if(!tcp[prefix]){lookup_command(s+prefix,2);return 1;}
 unsigned i=0;while(resolve[i]&&s[i]==resolve[i])i++;
 if(!resolve[i]){lookup_command(s+i,0);return 1;}
 i=0;while(echo[i]&&s[i]==echo[i])i++;
 if(!echo[i]){lookup_command(s+i,1);return 1;}
 if(!eq(s,"netlab"))return 0;
 if(!start()){say("NETLAB_UNAVAILABLE\n");return 1;}say("NETLAB_READY 192.0.2.1 (10s trusted VM only)\n");uint64_t t=ticks();int ok=1;for(unsigned long i=0;i<50000000ul&&ticks()-t<1000;i++){if(!poll(0)){ok=0;break;}__asm__ volatile("pause");}stop();say(ok?"NETLAB_STOP replies=":"NETLAB_DEVICE_ERROR replies=");console_number(stats.replies);say("\n");return 1;}
