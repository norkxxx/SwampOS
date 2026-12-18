#include "app_socket.h"
#include "http_download.h"

static uint32_t next_fd=1;

static void copy_bytes(uint8_t *dst, const uint8_t *src, size_t n) {
    for(size_t i=0;i<n;i++) dst[i]=src[i];
}

void socket_wipe(struct socket_set *set) {
    volatile uint8_t *p=(void *)set;
    for(size_t i=0;i<sizeof *set;i++) p[i]=0;
}

int net_target_valid(struct net_target t) {
    unsigned first=t.ip>>24;
    return !t.reserved && first && first!=127 && first<224 && t.port &&
           (t.protocol==SWP_TCP || t.protocol==SWP_UDP);
}

int net_target_equal(struct net_target a, struct net_target b) {
    return a.ip==b.ip && a.port==b.port && a.protocol==b.protocol &&
           net_target_valid(a) && net_target_valid(b);
}

static int decimal(const char **cursor, unsigned max, unsigned *out) {
    const char *s=*cursor;
    unsigned value=0;
    if(*s<'0' || *s>'9') return 0;
    if(*s=='0' && s[1]>='0' && s[1]<='9') return 0;
    while(*s>='0' && *s<='9') {
        value=value*10+(unsigned)(*s++-'0');
        if(value>max) return 0;
    }
    *out=value;
    *cursor=s;
    return 1;
}

int net_target_parse(const char *s, struct net_target *out) {
    struct net_target t={0};
    if(!s || !out) return 0;
    if(s[0]=='u' && s[1]=='d' && s[2]=='p') t.protocol=SWP_UDP;
    else if(s[0]=='t' && s[1]=='c' && s[2]=='p') t.protocol=SWP_TCP;
    else return 0;
    if(s[3]!=' ') return 0;
    s+=4;
    unsigned value;
    for(unsigned i=0;i<4;i++) {
        if(!decimal(&s,255,&value) || *s++!=(i==3?' ':'.')) return 0;
        t.ip=(t.ip<<8)|value;
    }
    if(!decimal(&s,65535,&value) || *s) return 0;
    t.port=(uint16_t)value;
    if(!net_target_valid(t)) return 0;
    *out=t;
    return 1;
}

static long open_socket(struct socket_set *set, uint64_t protocol) {
    if(protocol!=set->request.peer.protocol || !net_target_valid(set->request.peer))
        return -1;
    for(unsigned i=0;i<SOCKET_LIMIT;i++) {
        struct app_socket *d=&set->descriptors[i];
        if(d->state!=SOCK_FREE) continue;
        if(!next_fd) return -24;
        d->fd=next_fd++;
        d->state=SOCK_OPEN;
        return d->fd;
    }
    return -24;
}

static long stream_call(struct socket_set *set,struct app_socket *d,uint64_t op,
                        uint8_t *buf,size_t len) {
    struct net_stream *s=&d->stream;
    if(op==SWP_SYS_STREAM_OPEN) {
        if(d->peer.protocol!=SWP_TCP) return -93;
        if(d->state!=SOCK_BOUND||s->enabled) return -106;
        s->enabled=1;
        d->state=SOCK_QUEUED;
        set->last_error=0;
        return 0;
    }
    if(!s->enabled) return -107;
    if(d->state==SOCK_ERROR) return set->last_error=d->error;
    if(op==SWP_SYS_STREAM_SHUT) {s->shutdown=1;s->wait_write=0;return 0;}
    if(!len||len>STREAM_IO_MAX) return -90;
    if(op==SWP_SYS_STREAM_WRITE) {
        if(s->shutdown) return -32;
        size_t free=sizeof s->tx-s->pending;
        if(!free) {s->wait_write=1;return -11;}
        if(len>free)len=free;
        copy_bytes(s->tx+s->pending,buf,len);
        s->pending+=len;
        s->wait_write=0;
        return (long)len;
    }
    if(!s->available){
        if(s->eof && (!s->shutdown||d->state==SOCK_READY))return 0;
        s->wait_read=1;
        return -11;
    }
    if(len>s->available)len=s->available;
    copy_bytes(buf,s->rx,len);
    size_t preview=sizeof set->last_reply-set->last_len;
    if(preview>len)preview=len;
    copy_bytes(set->last_reply+set->last_len,s->rx,preview);
    set->last_len+=preview;
    if(set->capture){
        struct http_capture *c=set->capture;
        if(len>sizeof c->bytes-c->used)c->overflow=1;
        else{copy_bytes(c->bytes+c->used,s->rx,len);c->used+=len;}
    }
    set->stream_bytes+=len;
    set->delivered++;
    s->available-=len;
    copy_bytes(s->rx,s->rx+len,s->available);
    s->update=1;s->wait_read=0;
    return (long)len;
}

/* Called only after policy_check_mapped validated the entire user buffer. */
long socket_call(struct socket_set *set, uint64_t op, uint64_t a, uint64_t b, uint64_t c) {
    if(!set) return -1;
    if(op==SWP_SYS_SOCKET) return open_socket(set,a);
    if(op==SWP_SYS_NET_REQUEST) {
        if(b!=sizeof set->request || !net_target_valid(set->request.peer)) return -22;
        copy_bytes((void *)(uintptr_t)a,(const void *)&set->request,b);
        return (long)b;
    }
    uint64_t fd=(op==SWP_SYS_CLOSE || op==SWP_SYS_CONNECT || op==SWP_SYS_STREAM_OPEN || op==SWP_SYS_STREAM_SHUT)?a:c;
    struct app_socket *d=0;
    for(unsigned i=0;i<SOCKET_LIMIT;i++) {
        struct app_socket *entry=&set->descriptors[i];
        if(entry->state!=SOCK_FREE && entry->fd==fd) d=entry;
    }
    if(!d) return -9;
    if(op==SWP_SYS_CLOSE) {
        *d=(struct app_socket){0};
        return 0;
    }
    if(op==SWP_SYS_CONNECT) {
        if(d->state!=SOCK_OPEN) return -106;
        if(b!=set->request.peer.ip || c!=set->request.peer.port) return -1;
        d->peer=set->request.peer;
        d->state=SOCK_BOUND;
        return 0;
    }
    if(d->state==SOCK_OPEN) return -107;
    if(!net_target_equal(d->peer,set->request.peer)) return -1;
    if(op>=SWP_SYS_STREAM_OPEN && op<=SWP_SYS_STREAM_SHUT)
        return stream_call(set,d,op,(void *)(uintptr_t)a,b);
    if(d->stream.enabled)return -22;
    if(op==SWP_SYS_SOCKET_SEND) {
        if(!b || b>sizeof d->tx) return -90;
        if(d->state!=SOCK_BOUND) return -11;
        copy_bytes(d->tx,(const void *)(uintptr_t)a,b);
        d->tx_len=b;
        d->state=SOCK_QUEUED;
        set->last_error=0;
        return (long)b;
    }
    if(op!=SWP_SYS_SOCKET_RECV) return -38;
    if(d->state==SOCK_ERROR) {
        d->state=SOCK_BOUND;
        set->last_error=d->error;
        return d->error;
    }
    if(d->state!=SOCK_READY) return -11;
    if(b<d->rx_len) return -90;
    copy_bytes((void *)(uintptr_t)a,d->rx,d->rx_len);
    copy_bytes(set->last_reply,d->rx,d->rx_len);
    set->last_len=d->rx_len;
    set->delivered++;
    d->state=SOCK_BOUND;
    return (long)d->rx_len;
}
