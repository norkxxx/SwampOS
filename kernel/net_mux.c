#include "net_mux.h"

/* A single polled NIC lease and one independent protocol cursor per fd. */
static void release_flow(struct net_mux *m,struct net_flow *f,int error){
    struct app_socket *d=f->owner;
    if(!d)return;
    if(d->fd==f->fd && d->state==SOCK_WAIT){
        if(!error&&!d->stream.enabled){
            d->rx_len=f->session.received_bytes;
            for(size_t i=0;i<d->rx_len;i++)d->rx[i]=f->session.response[i];
        }
        d->error=error;
        d->state=error?SOCK_ERROR:SOCK_READY;
    }
    *f=(struct net_flow){0};
    m->count--;
}

void mux_fail(struct net_mux *m,int err){
    for(unsigned i=0;i<FLOW_COUNT;i++)release_flow(m,&m->flows[i],err);
}

void mux_drop(struct net_mux *m,const struct app_socket *d){
    for(unsigned i=0;i<FLOW_COUNT;i++)
        if(m->flows[i].owner==d)release_flow(m,&m->flows[i],-125);
}

void mux_init(struct net_mux *m,const uint8_t mac[6],uint32_t xid){
    *m=(struct net_mux){.port=(uint16_t)(xid&16383)};
    lookup_lease_begin(&m->request,mac,xid,0);
}

int mux_attach(struct net_mux *m,struct app_socket *d,uint32_t xid,uint64_t now){
    if(d->state!=SOCK_QUEUED||!net_target_valid(d->peer))return -22;
    mux_drop(m,d);
    for(unsigned i=0;i<FLOW_COUNT;i++){
        struct net_flow *f=&m->flows[i];
        if(f->owner)continue;
        struct lookup *s=&f->session;
        if(!lookup_transaction(s,m->request.local.mac,xid,d->peer,d->tx,d->tx_len))return -22;
        if(d->stream.enabled)s->stream=&d->stream;
        /* Partition ephemeral ports by slot so concurrent four-tuples differ. */
        s->port=(uint16_t)(49152+(m->port++%(16384/FLOW_COUNT))*FLOW_COUNT+i);
        f->owner=d;f->fd=d->fd;f->deadline=now+2000;
        d->state=SOCK_WAIT;
        if(m->bound)lookup_apply_lease(s,&m->lease);
        if(++m->count>m->peak)m->peak=m->count;
        return 0;
    }
    return -24;
}

static int same_route(const struct lookup *a,const struct lookup *b){
    for(unsigned j=0;j<4;j++)
        if(a->local.ip[j]!=b->local.ip[j]||a->router[j]!=b->router[j]||
           a->mask[j]!=b->mask[j])return 0;
    return 1;
}

void mux_tick(struct net_mux *m,uint64_t now){
    if(!m->count)return;
    if(m->bound&&now>=m->lease.expires){mux_fail(m,-110);return;}
    if(!m->bound||m->renewing){
        if(m->request.phase==RESOLVED){
            if(m->bound&&!same_route(&m->lease,&m->request)){mux_fail(m,-100);return;}
            if(m->request.expires<=now){mux_fail(m,-110);return;}
            m->lease=m->request;
            m->renew_at=now+(m->lease.expires-now)/2;
            m->leases++;
            for(unsigned i=0;i<FLOW_COUNT;i++){
                struct net_flow *f=&m->flows[i];
                if(!f->owner)continue;
                if(m->bound)f->session.expires=m->lease.expires;
                else lookup_apply_lease(&f->session,&m->lease);
            }
            m->bound=1;m->renewing=0;
        }else if(m->request.phase==REJECTED){mux_fail(m,-100);return;}
        else if(m->request.phase==EXPIRED){
            if(!m->bound){mux_fail(m,-110);return;}
            m->renewing=0;
            m->renew_at=now+1+(m->lease.expires-now)/2;
        }
    }
    if(m->bound&&!m->renewing&&now>=m->renew_at){
        lookup_lease_begin(&m->request,m->lease.local.mac,m->request.xid+1,&m->lease);
        m->renewing=1;
    }
    for(unsigned i=0;i<FLOW_COUNT;i++){
        struct net_flow *f=&m->flows[i];
        if(!f->owner)continue;
        if(f->owner->fd!=f->fd||f->owner->state!=SOCK_WAIT)release_flow(m,f,-125);
        else if(f->session.phase==RESOLVED)release_flow(m,f,0);
        else if(f->session.phase==REJECTED)release_flow(m,f,-104);
        else if(f->session.phase==EXPIRED||now>=f->deadline)release_flow(m,f,-110);
    }
}

void mux_input(struct net_mux *m,uint64_t now,const uint8_t *in,size_t n){
    mux_tick(m,now);
    if(!m->count)return;
    if(!m->bound||m->renewing)lookup_receive(&m->request,now,in,n);
    if(!m->bound)return;
    for(unsigned i=0;i<FLOW_COUNT;i++){
        struct net_flow *f=&m->flows[i];
        if(!f->owner)continue;
        struct lookup *s=&f->session;
        uint32_t rx=s->receive_next,tx=s->send_base;
        lookup_receive(s,now,in,n);
        if(rx!=s->receive_next||tx!=s->send_base)f->deadline=now+2000;
    }
}

size_t mux_output(struct net_mux *m,uint64_t now,uint8_t *out){
    mux_tick(m,now);
    if(!m->count)return 0;
    if(!m->bound||m->renewing){
        size_t n=lookup_send(&m->request,now,out);
        if(n||!m->bound)return n;
    }
    for(unsigned i=0;i<FLOW_COUNT;i++){
        struct net_flow *f=&m->flows[m->cursor++%FLOW_COUNT];
        if(!f->owner)continue;
        size_t n=lookup_send(&f->session,now,out);
        if(n)return n;
    }
    return 0;
}
