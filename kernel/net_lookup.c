#include "network/client.h"
#include "transport.h"

static const uint8_t broadcast[6]={255,255,255,255,255,255};
static uint16_t get16(const uint8_t *p){return ((uint16_t)p[0]<<8)|p[1];}
static uint32_t get32(const uint8_t *p){return ((uint32_t)get16(p)<<16)|get16(p+2);}
static void set16(uint8_t *p,uint16_t n){p[0]=n>>8;p[1]=n;}
static void set32(uint8_t *p,uint32_t n){set16(p,n>>16);set16(p+2,n);}
static int equal(const uint8_t *a,const uint8_t *b,size_t n){
 for(size_t i=0;i<n;i++)if(a[i]!=b[i])return 0;
 return 1;
}
static void copy(uint8_t *out,const uint8_t *in,size_t n){for(size_t i=0;i<n;i++)out[i]=in[i];}
static int unicast(const uint8_t ip[4]){return ip[0]&&ip[0]!=127&&ip[0]<224;}
static int mac_ok(const uint8_t m[6]){return !(m[0]&1)&&!equal(m,(const uint8_t[6]){0},6);}
static uint8_t lower(uint8_t c){return c>='A'&&c<='Z'?c+32:c;}

static size_t encode_name(uint8_t *out,const char *name){
 size_t pos=0;
 while(*name){
  if(pos>=253)return 0;
  size_t label=pos++,count=0;
  while(*name&&*name!='.'){
   uint8_t c=lower((uint8_t)*name++);
   if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||(count&&c=='-')))return 0;
   if(count==63||pos>=254)return 0;
   out[pos++]=c;count++;
  }
  if(!count||out[pos-1]=='-')return 0;
  out[label]=(uint8_t)count;
  if(*name)name++;
 }
 if(!pos)return 0;
 out[pos++]=0;return pos;
}

/* 0 is a DNS name, 1 is a dotted IPv4 literal, -1 is a malformed literal. */
static int literal_ip(const char *name,uint8_t out[4]){
 unsigned dots=0;
 for(const char *p=name;*p;p++){
  if(*p=='.')dots++;
  else if(*p<'0'||*p>'9')return 0;
 }
 if(!dots)return 0;
 for(unsigned i=0;i<4;i++){
  unsigned digits=0,value=0;
  while(*name>='0'&&*name<='9'){
   if(++digits>3)return -1;
   value=10*value+(unsigned)(*name++-'0');
  }
  if(!digits||value>255)return -1;
  out[i]=(uint8_t)value;
  if(i<3&&*name++!='.')return -1;
 }
 return *name?-1:1;
}

int lookup_is_literal(const char *name){
 uint8_t ip[4];
 return name&&literal_ip(name,ip)==1;
}

static void initialize(struct lookup *s,const uint8_t mac[6],uint32_t xid){
 *s=(struct lookup){.phase=DISCOVER,.xid=xid,.port=(uint16_t)(49152+(xid&16383)),.query=(uint16_t)(xid^(xid>>16))};
 copy(s->local.mac,mac,6);s->send_base=xid*33331u+1;
 s->remote_port=7;
}

int lookup_transaction(struct lookup *s,const uint8_t mac[6],uint32_t xid,
                       struct net_target peer,const uint8_t *data,size_t len){
 if(!s||!mac||!mac_ok(mac)||!data||(!len&&peer.protocol!=SWP_TCP)||len>sizeof s->payload||!peer.port||
    (peer.protocol!=SWP_TCP&&peer.protocol!=SWP_UDP))return 0;
 initialize(s,mac,xid);
 set32(s->answer,peer.ip);
 if(!unicast(s->answer))return 0;
 s->literal=1;s->transaction=1;
 s->remote_port=peer.port;s->tcp=peer.protocol==SWP_TCP;
 s->payload_len=len;copy(s->payload,data,len);
 return 1;
}

int lookup_begin(struct lookup *s,const uint8_t mac[6],uint32_t xid,const char *name){
 if(!s||!mac||!name||!mac_ok(mac))return 0;
 initialize(s,mac,xid);
 int literal=literal_ip(name,s->answer);
 if(literal<0){s->phase=REJECTED;return 0;}
 s->literal=(unsigned)literal;
 s->qlen=encode_name(s->qname,name);
 if(!s->qlen)s->phase=REJECTED;
 return s->qlen!=0;
}

static size_t dhcp_request(struct lookup *s,uint8_t *p){
 for(unsigned i=0;i<300;i++)p[i]=0;
 p[0]=1;p[1]=1;p[2]=6;set32(p+4,s->xid);set16(p+10,0x8000);
 copy(p+28,s->local.mac,6);set32(p+236,0x63825363);
 p[240]=53;p[241]=1;p[242]=s->phase==DISCOVER?1:3;
 size_t n=243;
 if(s->renewing){
  copy(p+12,s->local.ip,4);
 }else if(s->phase==REQUEST){
  p[n++]=50;p[n++]=4;copy(p+n,s->local.ip,4);n+=4;
  p[n++]=54;p[n++]=4;copy(p+n,s->server,4);n+=4;
 }
 p[n++]=55;p[n++]=4;p[n++]=1;p[n++]=3;p[n++]=6;p[n++]=51;p[n]=255;
 return 300;
}

static size_t dns_request(const struct lookup *s,uint8_t *p){
 for(unsigned i=0;i<12;i++)p[i]=0;
 set16(p,s->query);set16(p+2,0x0100);set16(p+4,1);
 copy(p+12,s->qname,s->qlen);
 set16(p+12+s->qlen,1);set16(p+14+s->qlen,1);
 return 16+s->qlen;
}

/* The stream cursor starts at the oldest unacknowledged byte. Retransmit
 * only the outstanding prefix. A blocked receiver advertises a zero window. */
static size_t stream_segment(struct lookup *s,uint64_t now,uint8_t *out){
 struct net_stream *q=s->stream;
 if(s->phase==TCP_LINGER && now-s->close_tick>=150 && !s->ack_due){
  s->phase=RESOLVED;return 0;
 }
 uint8_t flags=16;
 uint32_t seq=s->send_base+s->high_water;
 size_t count=0;
 int retry=!s->sends||now-s->last_send>=100;
 if(s->phase==TCP_SYN){
  if(!retry)return 0;
  if(s->sends>=4){s->phase=EXPIRED;return 0;}
  flags=2;seq=s->send_base-1;
  s->sends++;s->last_send=now;
 }else if(s->phase==TCP_STREAM&&retry&&!q->fin_acked&&(q->pending||q->shutdown)){
  if(s->sends>=10){s->phase=EXPIRED;return 0;}
  count=q->pending<s->window?q->pending:s->window;
  seq=s->send_base;
  if(count)flags|=8;
  if(q->shutdown&&count==q->pending&&count<s->window)flags|=1;
  if(!s->window){
   /* Persist probe requests a fresh ACK without consuming sequence space. */
   seq=s->send_base-1;
  }
  unsigned high=(unsigned)count+(flags&1);
  if(high>s->high_water)s->high_water=high;
  s->sends++;s->last_send=now;
 }else if(!s->ack_due&&!q->update)return 0;
 q->update=0;s->ack_due=0;
 copy(out,s->peer,6);copy(out+6,s->local.mac,6);set16(out+12,0x0800);
 uint8_t *ip=out+14,*t=ip+20;
 for(unsigned i=0;i<40;i++)ip[i]=0;
 ip[0]=0x45;set16(ip+2,40+count);ip[8]=64;ip[9]=6;
 copy(ip+12,s->local.ip,4);copy(ip+16,s->answer,4);set16(ip+10,net_checksum(ip,20));
 set16(t,s->port);set16(t+2,s->remote_port);set32(t+4,seq);set32(t+8,s->receive_next);
 t[12]=5<<4;t[13]=flags;set16(t+14,sizeof q->rx-q->available);
 if(count)copy(t+20,q->tx,count);
 set16(t+16,net_transport_checksum(ip,t,20+count));return 54+count;
}

static void stream_accept(struct lookup *s,uint64_t now,const struct tcp_view *t,
                          uint32_t ack,const uint8_t *data,size_t fresh){
 struct net_stream *q=s->stream;
 if(ack||t->window>s->window)s->sends=0;
 s->window=t->window;
 if(ack){
  unsigned bytes=ack;
  if(ack>q->pending){
   if(!q->shutdown||ack!=q->pending+1){s->phase=REJECTED;return;}
   bytes--;q->fin_acked=1;
  }
  s->high_water-=ack;s->send_base+=ack;
  q->pending-=bytes;q->sent+=bytes;
  copy(q->tx,q->tx+bytes,q->pending);
 }
 size_t space=sizeof q->rx-q->available;
 if(fresh){
  if(q->eof){s->ack_due=1;return;}
  size_t take=fresh<space?fresh:space;
  copy(q->rx+q->available,data,take);
  q->available+=take;q->received+=take;
  s->receive_next+=(uint32_t)take;s->ack_due=1;
 }
 if((t->flags&1)&&fresh<=space&&!q->eof){
  s->receive_next++;q->eof=1;s->ack_due=1;
 }
 if(q->fin_acked&&q->eof&&s->phase==TCP_STREAM){
  s->phase=TCP_LINGER;s->close_tick=now;s->ack_due=1;
 }
}

/* Single bounded TCP echo transaction. Sequence offsets are modulo 2^32.
 * high_water limits which acknowledgments can move the send cursor. */
static size_t tcp_send(struct lookup *s,uint64_t now,uint8_t *out){
 int retry=!s->sends||now-s->last_send>=100;
 if(s->phase==TCP_LINGER&&now-s->close_tick>=150&&!s->ack_due){
  s->phase=RESOLVED;return 0;
 }
 if(!retry&&!s->ack_due)return 0;
 if(s->phase==TCP_LINGER&&!s->ack_due)return 0;
 if(retry&&s->sends>=3){s->phase=EXPIRED;return 0;}
 uint8_t flags=0x10;unsigned count=0,offset=s->acknowledged;
 uint32_t seq=s->send_base+offset;
 if(s->phase==TCP_SYN){flags=2;seq=s->send_base-1;}
 else if(s->phase==TCP_STREAM&&retry&&offset<=s->payload_len){
  count=(unsigned)s->payload_len-offset;
  if(count>s->window)count=s->window;
  if(count)flags|=8;
  if(offset+count==s->payload_len&&count<s->window)flags|=1;
  unsigned high=offset+count+(flags&1);
  if(high>s->high_water)s->high_water=high;
 }else seq=s->send_base+s->high_water;
 if(retry){s->sends++;s->last_send=now;}
 s->ack_due=0;
 copy(out,s->peer,6);copy(out+6,s->local.mac,6);set16(out+12,0x0800);
 uint8_t *ip=out+14,*t=ip+20;
 for(unsigned i=0;i<40;i++)ip[i]=0;
 ip[0]=0x45;set16(ip+2,40+count);ip[8]=64;ip[9]=6;
 copy(ip+12,s->local.ip,4);copy(ip+16,s->answer,4);set16(ip+10,net_checksum(ip,20));
 set16(t,s->port);set16(t+2,s->remote_port);set32(t+4,seq);set32(t+8,s->receive_next);
 t[12]=5<<4;t[13]=flags;set16(t+14,512);
 if(count)copy(t+20,s->payload+offset,count);
 set16(t+16,net_transport_checksum(ip,t,20+count));return 54+count;
}

static void tcp_receive(struct lookup *s,uint64_t now,const uint8_t *ip,size_t len){
 struct tcp_view t;
 if(!tcp4_parse(ip,len,&t)||t.src!=s->remote_port||t.dst!=s->port)return;
 if(s->phase==TCP_SYN){
  if(t.ack!=s->send_base)return;
  if(t.flags==0x14){s->phase=REJECTED;return;}
  if(t.flags!=0x12||t.payload)return;
  s->receive_next=t.seq+1;s->window=t.window;
  s->phase=TCP_STREAM;s->sends=0;s->ack_due=1;return;
 }
 if(t.flags&2||!(t.flags&0x10))return;
 uint32_t ack=t.ack-s->send_base;
 if(ack>s->high_water)return;
 size_t skip=0;
 if(t.seq!=s->receive_next){
  uint32_t behind=s->receive_next-t.seq;
  if(behind>t.payload||(!t.payload&&!(t.flags&1))||(t.flags&4)){
   s->ack_due=1;return;
  }
  skip=behind;s->ack_due=1;
 }
 if(t.flags&4){s->phase=REJECTED;return;}
 if(s->stream){
  stream_accept(s,now,&t,ack,ip+len-t.payload+skip,t.payload-skip);
  return;
 }
 if(ack>=s->acknowledged){
  if(ack>s->acknowledged||t.window>s->window)s->sends=0;
  s->acknowledged=ack;s->window=t.window;
 }
 size_t fresh=t.payload-skip;
 if(fresh){
  if(s->peer_fin||fresh>sizeof s->response-s->received_bytes||
     (!s->transaction&&(fresh>s->payload_len-s->received_bytes||
       !equal(ip+len-fresh,s->payload+s->received_bytes,fresh)))){
   s->phase=REJECTED;return;
  }
  copy(s->response+s->received_bytes,ip+len-fresh,fresh);
  s->received_bytes+=(unsigned)fresh;s->receive_next+=(uint32_t)fresh;s->ack_due=1;
 }
 if(t.flags&1){
  if(s->peer_fin||(!s->transaction&&s->received_bytes!=s->payload_len)){s->phase=REJECTED;return;}
  s->receive_next++;s->peer_fin=1;s->ack_due=1;
 }
 if(s->phase==TCP_STREAM&&s->peer_fin&&s->acknowledged==s->payload_len+1){
  s->phase=TCP_LINGER;s->close_tick=now;s->sends=0;s->ack_due=1;
 }
}

static size_t ping_send(struct lookup *s,uint64_t now,uint8_t *out){
 uint8_t *ip=out+14,*p=ip+20;
 copy(out,s->peer,6);copy(out+6,s->local.mac,6);set16(out+12,0x0800);
 for(unsigned i=0;i<36;i++)ip[i]=0;
 ip[0]=0x45;set16(ip+2,36);ip[8]=64;ip[9]=1;
 copy(ip+12,s->local.ip,4);copy(ip+16,s->answer,4);set16(ip+10,net_checksum(ip,20));
 p[0]=8;set16(p+4,s->query);set16(p+6,s->sends);
 set32(p+8,s->xid);set32(p+12,(uint32_t)now);set16(p+2,net_checksum(p,16));
 s->ping_tick=now;
 return 50;
}
size_t lookup_send(struct lookup *s,uint64_t now,uint8_t *out){
 if(s->phase>=RESOLVED)return 0;
 if(s->phase>=NEIGHBOR&&now>=s->expires){s->phase=EXPIRED;return 0;}
 if(s->phase>=TCP_SYN)return s->stream?stream_segment(s,now,out):tcp_send(s,now,out);
 if(s->sends&&now-s->last_send<100)return 0;
 if(s->sends==3){s->phase=EXPIRED;return 0;}
 s->sends++;s->last_send=now;
 int dns=s->phase==QUESTION,echo=s->phase==ECHO;
 if(echo&&s->ping)return ping_send(s,now,out);
 copy(out,(dns||echo)?s->peer:broadcast,6);copy(out+6,s->local.mac,6);
 if(s->phase==NEIGHBOR||s->phase==ECHO_NEIGHBOR){
  set16(out+12,0x0806);uint8_t *a=out+14;
  set16(a,1);set16(a+2,0x0800);a[4]=6;a[5]=4;set16(a+6,1);
  copy(a+8,s->local.mac,6);copy(a+14,s->local.ip,4);
  for(unsigned i=18;i<24;i++)a[i]=0;
  copy(a+24,s->next_hop,4);return 42;
 }
 set16(out+12,0x0800);uint8_t *ip=out+14,*udp=ip+20,*data=udp+8;
 size_t n;
 if(echo){n=s->payload_len;copy(data,s->payload,n);}
 else n=dns?dns_request(s,data):dhcp_request(s,data);
 for(unsigned i=0;i<20;i++)ip[i]=0;
 ip[0]=0x45;set16(ip+2,28+n);ip[8]=64;ip[9]=17;
 if(dns||echo||s->renewing)copy(ip+12,s->local.ip,4);
 copy(ip+16,dns?s->dns:echo?s->answer:broadcast,4);set16(ip+10,net_checksum(ip,20));
 set16(udp,(dns||echo)?s->port:68);set16(udp+2,dns?53:echo?s->remote_port:67);set16(udp+4,8+n);set16(udp+6,0);
 uint16_t sum=net_transport_checksum(ip,udp,8+n);set16(udp+6,sum?sum:65535);
 return 42+n;
}

static void advance(struct lookup *s,enum lookup_phase phase){s->phase=phase;s->sends=0;}
static void select_endpoint(struct lookup *s){
 if(!s->payload_len&&!s->stream&&!s->ping){advance(s,RESOLVED);return;}
 uint32_t mask=get32(s->mask),addr=get32(s->answer),local=get32(s->local.ip),hosts=~mask;
 const uint8_t *hop=((addr^local)&mask)?s->router:s->answer;
 if(!unicast(s->answer)||addr==local||!unicast(hop)||((get32(hop)^local)&mask)||get32(hop)==local||
    (hosts>1&&(!(get32(hop)&hosts)||(get32(hop)&hosts)==hosts))){
  advance(s,REJECTED);return;
 }
 if(equal(hop,s->next_hop,4))advance(s,s->tcp?TCP_SYN:ECHO);
 else{copy(s->next_hop,hop,4);advance(s,ECHO_NEIGHBOR);}
}
void lookup_lease_begin(struct lookup *s,const uint8_t mac[6],uint32_t xid,const struct lookup *old){
 initialize(s,mac,xid);s->literal=1;
 if(old){
  s->renewing=1;s->phase=REQUEST;
  s->local=old->local;copy(s->server,old->server,4);
 }
}

void lookup_apply_lease(struct lookup *s,const struct lookup *l){
 s->local=l->local;
 copy(s->mask,l->mask,4);copy(s->router,l->router,4);
 copy(s->dns,l->dns,4);copy(s->server,l->server,4);
 s->expires=l->expires;
 select_endpoint(s);
}

static void lease_reply(struct lookup *s,uint64_t now,const uint8_t *ip,const uint8_t *p,size_t n){
 struct dhcp_view d;
 if(!dhcp_parse(p,n,&d)||get32(p+4)!=s->xid||!equal(p+28,s->local.mac,6)||
    !unicast(d.server)||!equal(ip+12,d.server,4))return;
 if(!equal(ip+16,broadcast,4)&&!equal(ip+16,d.address,4))return;
 if(s->phase==REQUEST&&d.type==6&&equal(d.server,s->server,4)){advance(s,REJECTED);return;}
 if(!unicast(d.address))return;
 if(s->phase==DISCOVER&&d.type==2){
  copy(s->server,d.server,4);copy(s->local.ip,d.address,4);advance(s,REQUEST);return;
 }
 if(s->phase!=REQUEST||d.type!=5||!equal(s->server,d.server,4)||!equal(s->local.ip,d.address,4)||
    !d.lease||(!s->literal&&(!unicast(d.dns)||equal(d.dns,d.address,4))))return;
 uint32_t mask=get32(d.mask),hostmask=~mask,addr=get32(d.address);
 if(!mask||(hostmask&(hostmask+1)))return;
 const uint8_t *hop=((get32(d.dns)^addr)&mask)?d.router:d.dns;
 if(!s->literal&&(!unicast(hop)||((get32(hop)^addr)&mask)||equal(hop,d.address,4)))return;
 if(hostmask>1&&(!(addr&hostmask)||(addr&hostmask)==hostmask||
                 (!s->literal&&(!(get32(hop)&hostmask)||(get32(hop)&hostmask)==hostmask))))return;
 copy(s->mask,d.mask,4);copy(s->router,d.router,4);
 copy(s->dns,d.dns,4);copy(s->next_hop,hop,4);
 s->expires=now+(uint64_t)d.lease*100;
 if(s->literal){
  for(unsigned i=0;i<4;i++)s->next_hop[i]=0;
  select_endpoint(s);
 }else advance(s,NEIGHBOR);
}

/* dns_parse validates every encoded name and RR boundary first. Compare the
 * expanded owner to the question; a pointer can only move backward. */
static int same_name(const struct lookup *s,const uint8_t *p,size_t n,size_t off,size_t *after){
 size_t matched=0;int match=1,jumped=0;
 for(unsigned step=0;off<n&&step<128;step++){
  uint8_t len=p[off++];
  if((len&0xc0)==0xc0){
   if(off>=n)return 0;
   size_t target=((size_t)(len&63)<<8)|p[off++];
   if(target<12||target>=off-2)return 0;
   if(!jumped)*after=off;
   jumped=1;off=target;continue;
  }
  if(len>63||len>n-off)return 0;
  if(matched>=s->qlen||s->qname[matched]!=len)match=0;
  matched++;
  if(!len){if(!jumped)*after=off;return match&&matched==s->qlen;}
  for(unsigned i=0;i<len;i++,matched++)
   if(matched>=s->qlen||s->qname[matched]!=lower(p[off+i]))match=0;
  off+=len;
 }
 return 0;
}
static void dns_reply(struct lookup *s,const uint8_t *p,size_t n){
 struct dns_view d;size_t off=12;
 if(!dns_parse(p,n,&d)||d.id!=s->query||d.questions!=1||(d.flags&0xfa00)!=0x8000)return;
 if(!same_name(s,p,n,12,&off)||get16(p+off)!=1||get16(p+off+2)!=1)return;
 if(d.flags&15){advance(s,REJECTED);return;}
 off+=4;
 for(unsigned i=0;i<d.answers;i++){
  size_t end=off;int match=same_name(s,p,n,off,&end);
  if(end==off||n-end<10)return;
  size_t len=get16(p+end+8);off=end+10+len;
  if(match&&get16(p+end)==1&&get16(p+end+2)==1&&len==4){
   copy(s->answer,p+end+10,4);
   select_endpoint(s);
   return;
  }
 }
 advance(s,REJECTED);
}

void lookup_receive(struct lookup *s,uint64_t now,const uint8_t *in,size_t n){
 if((!s->sends&&s->phase<TCP_STREAM)||s->phase>=RESOLVED||n<14||n>NET_MAX_FRAME||!mac_ok(in+6)||equal(in+6,s->local.mac,6))return;
 if(!equal(in,s->local.mac,6)&&!(s->phase<NEIGHBOR&&equal(in,broadcast,6)))return;
 if(s->phase>=NEIGHBOR&&now>=s->expires){advance(s,EXPIRED);return;}
 if(s->phase==NEIGHBOR||s->phase==ECHO_NEIGHBOR){
  const uint8_t *a=in+14;
  if(n>=42&&get16(in+12)==0x0806&&get16(a)==1&&get16(a+2)==0x0800&&a[4]==6&&a[5]==4&&get16(a+6)==2&&
     equal(a+8,in+6,6)&&equal(a+14,s->next_hop,4)&&equal(a+18,s->local.mac,6)&&equal(a+24,s->local.ip,4)){
   copy(s->peer,in+6,6);advance(s,s->phase==NEIGHBOR?QUESTION:(s->tcp?TCP_SYN:ECHO));
  }
  return;
 }
 if(n<42||get16(in+12)!=0x0800)return;
 const uint8_t *ip=in+14,*u=ip+20;
 size_t len=get16(ip+2);
 if(s->phase>=TCP_SYN){
  if(len>=40&&len<=n-14&&equal(in+6,s->peer,6)&&equal(ip+12,s->answer,4)&&equal(ip+16,s->local.ip,4))
   tcp_receive(s,now,ip,len);
  return;
 }
 if(s->phase==ECHO&&s->ping){
  if(len==36&&len<=n-14&&ip[0]==0x45&&ip[8]&&ip[9]==1&&!(get16(ip+6)&0xbfff)&&
     !net_checksum(ip,20)&&!net_checksum(u,16)&&equal(in+6,s->peer,6)&&
     equal(ip+12,s->answer,4)&&equal(ip+16,s->local.ip,4)&&!get16(u)&&
     get16(u+4)==s->query&&get16(u+6)==s->sends&&get32(u+8)==s->xid&&
     get32(u+12)==(uint32_t)s->ping_tick)advance(s,RESOLVED);
  return;
 }
 if(ip[0]!=0x45||len<28||len>n-14||!ip[8]||ip[9]!=17||(get16(ip+6)&0xbfff)||
    net_checksum(ip,20)||get16(u+4)!=len-20||(get16(u+6)&&net_transport_checksum(ip,u,len-20)))return;
 if(s->phase==QUESTION){
  if(equal(in+6,s->peer,6)&&equal(ip+12,s->dns,4)&&equal(ip+16,s->local.ip,4)&&
     get16(u)==53&&get16(u+2)==s->port)dns_reply(s,u+8,len-28);
 }else if(s->phase==ECHO){
  if(equal(in+6,s->peer,6)&&equal(ip+12,s->answer,4)&&equal(ip+16,s->local.ip,4)&&
     get16(u)==s->remote_port&&get16(u+2)==s->port){
   size_t body=len-28;
   if(body>sizeof s->response){advance(s,REJECTED);return;}
   if(!s->transaction&&(body!=s->payload_len||!equal(u+8,s->payload,body)))return;
   copy(s->response,u+8,body);s->received_bytes=(unsigned)body;
   advance(s,RESOLVED);
  }
 }else if(get16(u)==67&&get16(u+2)==68)lease_reply(s,now,ip,u+8,len-28);
}
