#include "network/client.h"
#include "transport.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const uint8_t mac[]={2,0,0,1,2,3},peer[]={2,0,0,4,5,6};
static const uint8_t local[]={192,0,2,1},dns[]={192,0,2,2};
static void put16(uint8_t *p,unsigned n){p[0]=n>>8;p[1]=n;}
static void fixture(struct lookup *s){
 assert(lookup_begin(s,mac,1234,"SwAmP.TeSt."));
 memcpy(s->local.ip,local,4);memcpy(s->dns,dns,4);memcpy(s->peer,peer,6);
 s->phase=QUESTION;s->expires=2000;s->sends=1;
}
static size_t reply(struct lookup *s,uint8_t *buf){
 memset(buf,0,NET_MAX_FRAME);memcpy(buf,mac,6);memcpy(buf+6,peer,6);put16(buf+12,0x800);
 uint8_t *ip=buf+14,*udp=ip+20,*p=udp+8;
 ip[0]=0x45;ip[8]=64;ip[9]=17;memcpy(ip+12,dns,4);memcpy(ip+16,local,4);
 put16(p,s->query);put16(p+2,0x8180);put16(p+4,1);put16(p+6,1);
 memcpy(p+12,s->qname,s->qlen);size_t end=12+s->qlen;
 const uint8_t tail[]={0,1,0,1,0xc0,12,0,1,0,1,0,0,0,60,0,4,192,0,2,77};
 memcpy(p+end,tail,sizeof tail);size_t n=end+sizeof tail;
 put16(ip+2,28+n);put16(ip+10,net_checksum(ip,20));
 put16(udp,53);put16(udp+2,s->port);put16(udp+4,n+8);
 return 42+n;
}
int main(void){
 struct lookup s,t;
 assert(lookup_is_literal("192.0.2.12")&&!lookup_is_literal(NULL));
 const char *names[]={"192.0.2.1.", "1.2.3.4.example", "1.2.3.256","1.2.3","2","example.org",""};
 for(unsigned i=0;i<sizeof names/sizeof names[0];i++){
  assert(!lookup_is_literal(names[i]));
  if(lookup_begin(&s,mac,1,names[i]))assert(!s.literal);
 }
 uint8_t frame[NET_MAX_FRAME+2],packet[NET_MAX_FRAME];
 const char *invalid[]={"","a..b","-bad","swamp-.test",".test","bad/test","bad test"};
 for(size_t i=0;i<sizeof invalid/sizeof invalid[0];i++)assert(!lookup_begin(&s,mac,1,invalid[i]));
 char long_label[66];memset(long_label,'a',65);long_label[65]=0;
 assert(!lookup_begin(&s,mac,1,long_label));long_label[63]=0;
 assert(lookup_begin(&s,mac,1,long_label));
 memset(frame,0xa6,sizeof frame);
 assert(lookup_send(&s,0,frame+1)==342);
 assert(!lookup_send(&s,99,frame+1)&&lookup_send(&s,100,frame+1)==342);
 assert(lookup_send(&s,200,frame+1)==342&&!lookup_send(&s,300,frame+1)&&s.phase==EXPIRED);
 assert(frame[0]==0xa6&&frame[sizeof frame-1]==0xa6);
 fixture(&s);size_t n=reply(&s,packet);
 for(size_t i=0;i<n;i++){t=s;lookup_receive(&t,5,packet,i);assert(t.phase==QUESTION);}
 for(size_t i=0;i<6;i++){
  const unsigned offsets[]={0,6,22,34,36,42};packet[offsets[i]]^=1;
  t=s;lookup_receive(&t,5,packet,n);assert(t.phase==QUESTION);packet[offsets[i]]^=1;
 }
 t=s;lookup_receive(&t,2000,packet,n);assert(t.phase==EXPIRED);
 t=s;lookup_receive(&t,5,packet,n);assert(t.phase==RESOLVED&&t.answer[3]==77);
 uint8_t *name=packet+42+12+s.qlen+4;
 name[1]=(uint8_t)(name-(packet+42));t=s;lookup_receive(&t,0,packet,n);assert(t.phase==QUESTION);
 name[1]=18;t=s;lookup_receive(&t,0,packet,n);assert(t.phase==REJECTED); /* owner is test, not swamp.test */
 uint8_t opts[280]={2,1,6};memcpy(opts+236,"\x63\x82\x53\x63",4);
 const uint8_t bad[]={53,1,5,6,4,192,0,2,1,6,4,192,0,2,2,255};
 memcpy(opts+240,bad,sizeof bad);struct dhcp_view lease;
 assert(!dhcp_parse(opts,240+sizeof bad,&lease));
 puts("PASS hostname bounds, retransmission cap, frame truncation, peer binding, lease expiry, DNS owner/pointer validation, duplicate DHCP DNS option");
}
