#include "net_apps.h"
#include "virtio_net.h"
#include "storage.h"
#include "user.h"
#include "core.h"
#include "audit.h"

extern void console_number(uint64_t);
extern void console_write(const char *,size_t);
static void say(const char *s){
    size_t n=0;
    while(s[n])n++;
    console_write(s,n);
}

struct net_job {
    struct socket_set sockets;
    struct net_permit permit;
    uint64_t id;
    const char *state;
    int live, error;
    char path[64];
    uint8_t result[NET_REPLY_MAX];
    size_t length;
};
static struct net_job jobs[NET_CLIENTS];
static unsigned next_slot, next_descriptor;
static struct app_socket *inflight;

static const char *prefix(const char *s,const char *word){
    while(*word)if(*s++!=*word++)return 0;
    return s;
}

static void print_peer(struct net_target t){
    say(t.protocol==SWP_TCP?"tcp ":"udp ");
    for(int shift=24;shift>=0;shift-=8){
        console_number((t.ip>>shift)&255);
        if(shift)say(".");
    }
    say(" ");console_number(t.port);
}

static void status(void){
    for(unsigned i=0;i<NET_CLIENTS;i++){
        struct net_job *j=&jobs[i];
        if(!j->id)continue;
        say("slot=");console_number(i);say(" pid=");console_number(j->id);
        say(" ");say(j->path);say(" ");say(j->state);
        if(j->error){say(" errno=");console_number((unsigned)-j->error);}
        if(j->length){
            say(" reply=");
            for(size_t k=0;k<j->length;k++){
                uint8_t b=j->result[k];
                char c=b>=32&&b<=126?(char)b:'.';
                console_write(&c,1);
            }
        }
        say("\n");
    }
}

static void finish(struct net_job *j,const char *state,int error){
    for(unsigned i=0;i<SOCKET_LIMIT;i++){
        if(inflight==&j->sockets.descriptors[i]){
            net_device_cancel();
            inflight=0;
        }
    }
    user_net_cancel((unsigned)(j-jobs));
    socket_wipe(&j->sockets);
    j->live=0;j->state=state;j->error=error;
}

static void launch(const char *path,const char *text){
    struct user_image image;
    struct net_permit permit;
    size_t n=0;
    while(text[n]&&n<=NET_REQUEST_MAX)n++;
    if(!n||n>NET_REQUEST_MAX||!storage_net_image(path,&permit,&image)){
        say("Invalid ELF or request (1-64 bytes).\n");return;
    }
    unsigned slot=next_slot;
    for(unsigned i=0;i<NET_CLIENTS&&jobs[slot].live;i++)slot=(slot+1)%NET_CLIENTS;
    struct net_job *j=&jobs[slot];
    if(j->live){say("Network slots full.\n");return;}
    *j=(struct net_job){.permit=permit,.state="ready"};
    for(unsigned i=0;path[i];i++)j->path[i]=path[i];
    j->sockets.request.peer=permit.peer;
    j->sockets.request.length=(uint32_t)n;
    for(size_t i=0;i<n;i++)j->sockets.request.data[i]=(uint8_t)text[i];
    j->id=user_net_start(slot,&image,&j->sockets);
    if(!j->id){socket_wipe(&j->sockets);say("Network launch failed.\n");return;}
    j->live=1;next_slot=(slot+1)%NET_CLIENTS;
    say("Network client slot=");console_number(slot);say(" pid=");console_number(j->id);say("\n");
}

int net_apps_command(const char *s){
    if(prefix(s,"net-status")&&!s[10]){status();return 1;}
    const char *p=prefix(s,"net-stop ");
    if(p){
        unsigned slot=(unsigned)(p[0]-'0');
        if(slot>=NET_CLIENTS||p[1]||!jobs[slot].live)say("No active slot.\n");
        else{finish(&jobs[slot],"stopped",0);say("Network client stopped.\n");}
        return 1;
    }
    enum {ALLOW,REVOKE,SHOW,RUN} op;
    if((p=prefix(s,"net-allow ")))op=ALLOW;
    else if((p=prefix(s,"net-revoke ")))op=REVOKE;
    else if((p=prefix(s,"net-show ")))op=SHOW;
    else if((p=prefix(s,"net-run ")))op=RUN;
    else return 0;
    char path[64];size_t n=0;
    while(*p&&*p!=' '&&n+1<sizeof path)path[n++]=*p++;
    path[n]=0;
    if(!n||((op==RUN||op==ALLOW)?*p!=' ':*p!=0)){
        say("Invalid network command arguments.\n");return 1;
    }
    if(op==RUN)launch(path,p+1);
    else if(op==SHOW){
        struct net_permit permit;struct user_image image;
        if(!storage_net_image(path,&permit,&image))say("Invalid ELF");
        else if(!permit.token)say("Network denied");
        else print_peer(permit.peer);
        say("\n");
    }else if(op==REVOKE){
        say(storage_net_rule(path,0)?"Endpoint revoked.\n":"Invalid ELF.\n");
    }else{
        struct net_target peer;
        if(!net_target_parse(p+1,&peer))say("Usage: net-allow PATH udp|tcp IPv4 PORT\n");
        else say(storage_net_rule(path,&peer)?"Endpoint granted.\n":"Grant refused.\n");
    }
    return 1;
}

/* Revalidate the mount and grant before touching an RX/TX queue or entering ring 3.
 * Only one request owns the legacy NIC. Each process has its own queue and VM. */
static void step_job(unsigned i){
    struct net_job *j=&jobs[i];
    if(!j->live)return;
    if(j->permit.token&&!storage_net_valid(&j->permit)){
        audit_add(&kernel_audit,5,-1,j->id);
        finish(j,"revoked",0);return;
    }
    for(unsigned k=0;k<SOCKET_LIMIT;k++){
        enum socket_state state=j->sockets.descriptors[k].state;
        if(state==SOCK_WAIT||state==SOCK_QUEUED)return;
    }
    int rc=user_net_step(i);
    if(!rc){
        if(!j->permit.token){finish(j,"denied",0);return;}
        j->state="queued";return;
    }
    if(rc==-13){finish(j,"denied",0);return;}
    if(rc<0){finish(j,"failed",j->sockets.last_error);return;}
    j->length=j->sockets.last_len;
    for(size_t k=0;k<j->length;k++)j->result[k]=j->sockets.last_reply[k];
    finish(j,j->sockets.delivered?"completed":"exited",0);
}

void net_apps_poll(void){
    for(unsigned i=0;i<NET_CLIENTS;i++)step_job(i);
    if(inflight){
        int rc=net_device_poll(inflight);
        if(!rc)return;
        inflight->state=rc>0?SOCK_READY:SOCK_ERROR;
        inflight->error=rc>0?0:rc;
        inflight=0;
    }
    unsigned total=NET_CLIENTS*SOCKET_LIMIT;
    for(unsigned i=0;i<total;i++){
        unsigned index=(next_descriptor+i)%total;
        struct net_job *j=&jobs[index%NET_CLIENTS];
        struct app_socket *d=&j->sockets.descriptors[index/NET_CLIENTS];
        if(!j->live||d->state!=SOCK_QUEUED)continue;
        next_descriptor=(index+1)%total;
        if(!net_target_equal(d->peer,j->permit.peer)){
            finish(j,"denied",0);return;
        }
        int rc=net_device_begin(d);
        if(rc<0){d->error=rc;d->state=SOCK_ERROR;return;}
        d->state=SOCK_WAIT;j->state="waiting";inflight=d;
        return;
    }
}
