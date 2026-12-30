#include "net_apps.h"
#include "jobs.h"
#include "virtio_net.h"
#include "storage.h"
#include "user.h"
#include "core.h"
#include "audit.h"
#include "http_download.h"
#include "vpn_policy.h"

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
    uint64_t stream_bytes;
};
static struct net_job jobs[NET_CLIENTS];
static struct http_capture captures[NET_CLIENTS];
static unsigned next_slot;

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
    net_device_status();
    for(unsigned i=0;i<NET_CLIENTS;i++){
        struct net_job *j=&jobs[i];
        if(!j->id)continue;
        say("slot=");console_number(i);say(" pid=");console_number(j->id);
        say(" ");say(j->path);say(" ");say(j->state);
        if(j->error){say(" errno=");console_number((unsigned)-j->error);}
        if(j->stream_bytes){say(" bytes=");console_number(j->stream_bytes);}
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
        net_device_cancel(&j->sockets.descriptors[i]);
    }
    user_net_cancel((unsigned)(j-jobs));
    if(j->sockets.capture){
        volatile uint8_t *data=(void *)j->sockets.capture;
        for(size_t i=0;i<sizeof(struct http_capture);i++)data[i]=0;
    }
    socket_wipe(&j->sockets);
    j->live=0;j->state=state;j->error=error;
}

const char *net_job_name(unsigned slot,uint64_t pid){
    if(slot>=NET_CLIENTS||!jobs[slot].live||jobs[slot].id!=pid)return 0;
    return jobs[slot].path;
}
int net_job_end(unsigned slot,uint64_t pid){
    if(!net_job_name(slot,pid))return 0;
    finish(&jobs[slot],"stopped",0);
    return 1;
}

static void launch(const char *path,const char *text,const char *destination){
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
    if(destination){
        j->sockets.capture=&captures[slot];
        for(unsigned i=0;destination[i];i++)captures[slot].name[i]=destination[i];
    }
    j->live=1;next_slot=(slot+1)%NET_CLIENTS;
    say("Network client slot=");console_number(slot);say(" pid=");console_number(j->id);say("\n");
}

static int command_is(const char *s,const char *name){
    const char *end=prefix(s,name);
    return end&&!*end;
}

static const char *const client_paths[NET_RULE_CLIENTS]={
    "/bin/net-udp","/bin/net-tcp","/bin/net-stream","/bin/http"
};

void net_apps_snapshot(struct net_summary *summary){
    for(unsigned i=0;i<NET_RULE_CLIENTS;i++)
        summary->route[i]=storage_net_info(client_paths[i],&summary->peer[i]);
    summary->revision=storage_net_revision();
}

enum peer_result net_apps_edit(const struct peer_editor *edit,unsigned action,int admin){
    if(admin!=1||!edit||!edit->client||edit->client>NET_RULE_CLIENTS)return PEER_DENIED;
    if(edit->revision!=storage_net_revision())return PEER_STALE;
    const char *path=client_paths[edit->client-1];
    if(action==NET_DROP_PEER)
        return storage_net_rule(path,0)?PEER_REMOVED:PEER_DENIED;
    if(edit->result==PEER_TOOLONG)return PEER_TOOLONG;
    if(action!=NET_SAVE_PEER||!edit->length||edit->length>=sizeof edit->address||
       edit->address[edit->length])return PEER_INVALID;
    /* Bind the transport to the built-in executable, never to GUI text. */
    const char *proto=edit->client==1?"udp ":"tcp ";
    char spec[4+sizeof edit->address];
    for(unsigned i=0;i<4;i++)spec[i]=proto[i];
    for(unsigned i=0;i<edit->length;i++){
        if(!edit->address[i])return PEER_INVALID;
        spec[i+4]=edit->address[i];
    }
    spec[4+edit->length]=0;
    struct net_target t;
    if(!net_target_parse(spec,&t))return PEER_INVALID;
    if(storage_net_route(path,-1)!=VPN_DIRECT||!storage_net_rule(path,&t))return PEER_DENIED;
    return PEER_SAVED;
}

static int set_lock(int lock){
    if(!vpn_set_lock(lock))return 0;
    if(lock){
        for(unsigned i=0;i<NET_CLIENTS;i++)
            if(jobs[i].live)finish(&jobs[i],"locked",-13);
    }
    audit_add(&kernel_audit,6,0,lock);
    return 1;
}

static int set_dns(int mode){
    if(!storage_net_dns(mode))return 0;
    for(unsigned i=0;i<NET_CLIENTS;i++){
        struct net_job *j=&jobs[i];
        if(j->live&&j->permit.token&&!vpn_port_permitted(j->permit.peer.port))
            finish(j,"dns-revoked",-13);
    }
    return 1;
}

int net_apps_policy(unsigned action,int admin){
    if(admin!=1||action<NET_LOCK_ENABLE||action>=NET_POLICY_END)return 0;
    if(action<NET_DNS_BASE)return set_lock(action==NET_LOCK_ENABLE);
    if(action<NET_ROUTE_BASE)return set_dns((int)(action-NET_DNS_BASE));
    unsigned code=action-NET_ROUTE_BASE;
    return storage_net_route(client_paths[code/3],(int)(code%3))>=0;
}

static int route_command(const char *s){
    if(command_is(s,"vpn-dns")||prefix(s,"vpn-dns ")){
        if(s[7]){
            int mode;
            if(command_is(s+8,"direct"))mode=VPN_DIRECT;
            else if(command_is(s+8,"required"))mode=VPN_REQUIRED;
            else if(command_is(s+8,"block"))mode=VPN_BLOCK;
            else{say("Usage: vpn-dns [direct|required|block]\n");return 1;}
            if(!set_dns(mode)){say("DNS policy unchanged.\n");return 1;}
        }
        if(vpn_dns_mode()==VPN_REQUIRED)say("DNS requires VPN. No tunnel, DNS blocked.\n");
        else if(vpn_dns_mode()==VPN_BLOCK)say("DNS blocked by policy.\n");
        else say(vpn_locked()?"DNS direct blocked by VPN lock.\n":"DNS direct.\n");
        return 1;
    }
    if(command_is(s,"vpn-lock")||prefix(s,"vpn-lock ")){
        if(s[8]){
            if(command_is(s+9,"on"))set_lock(1);
            else if(command_is(s+9,"off"))set_lock(0);
            else{say("Usage: vpn-lock [on|off]\n");return 1;}
        }
        say(vpn_locked()?"VPN lock ON. Direct traffic blocked.\n":"VPN lock OFF. Endpoint grants required.\n");
        return 1;
    }
    const char *p=prefix(s,"net-route ");
    if(!p)return 0;
    char path[64];size_t n=0;
    while(*p&&*p!=' '&&n+1<sizeof path)path[n++]=*p++;
    path[n]=0;
    int mode=-1;
    if(*p){
        if(command_is(p," direct"))mode=VPN_DIRECT;
        else if(command_is(p," required"))mode=VPN_REQUIRED;
        else if(command_is(p," block"))mode=VPN_BLOCK;
        else{say("Usage: net-route PATH [direct|required|block]\n");return 1;}
    }
    int result=storage_net_route(path,mode);
    if(result<0)say("Invalid application or route table full.\n");
    else if(result==VPN_REQUIRED)say("VPN required. No tunnel, traffic blocked.\n");
    else if(result==VPN_BLOCK)say("Route blocked.\n");
    else say(vpn_locked()?"Direct route blocked by VPN lock.\n":"Direct route, endpoint grant required.\n");
    return 1;
}

int net_apps_command(const char *s){
    if(route_command(s))return 1;
    if(prefix(s,"wget ")){
        char path[NET_REQUEST_MAX+1];unsigned n=0;
        const char *p=s+5;
        while(*p&&*p!=' '&&n<NET_REQUEST_MAX)path[n++]=*p++;
        path[n]=0;
        if(path[0]!='/'||*p++!=' '||!*p){say("Usage: wget /path RAMFILE\n");return 1;}
        for(unsigned k=0;p[k];k++){
            if(k>=RAMFS_NAME-1||p[k]==' '){say("Invalid destination.\n");return 1;}
        }
        launch("/bin/http",path,p);return 1;
    }
    if(prefix(s,"http-get ")){launch("/bin/http",s+9,0);return 1;}
    if((prefix(s,"net-status")&&!s[10])||(prefix(s,"netstat")&&!s[7])){status();return 1;}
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
    if(op==RUN)launch(path,p+1,0);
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
 * No frame is polled until all live grants have been checked. */
static void step_job(unsigned i){
    struct net_job *j=&jobs[i];
    if(!j->live)return;
    if(j->permit.token&&!storage_net_valid(&j->permit)){
        audit_add(&kernel_audit,5,-1,j->id);
        finish(j,"revoked",0);return;
    }
    unsigned blocked=0,ready=0;
    for(unsigned k=0;k<SOCKET_LIMIT;k++){
        struct app_socket *d=&j->sockets.descriptors[k];
        struct net_stream *s=&d->stream;
        if(d->state==SOCK_READY||d->state==SOCK_ERROR)ready++;
        if(d->state!=SOCK_WAIT&&d->state!=SOCK_QUEUED)continue;
        if(!s->enabled){blocked++;continue;}
        if(s->wait_read||s->wait_write){
            blocked++;
            if((s->wait_read&&(s->available||(s->eof&&!s->shutdown)))||
               (s->wait_write&&s->pending<sizeof s->tx))ready++;
        }
    }
    if(blocked&&!ready)return;
    int rc=user_net_step(i);
    if(!rc){
        if(!j->permit.token){finish(j,"denied",0);return;}
        j->state="queued";return;
    }
    if(rc==-13){finish(j,"denied",0);return;}
    if(rc<0){finish(j,"failed",j->sockets.last_error);return;}
    if(j->sockets.capture){
        int err=http_save(&live_ramfs,j->sockets.capture);
        j->stream_bytes=j->sockets.stream_bytes;
        finish(j,err?"save-failed":"saved",err);
        return;
    }
    j->stream_bytes=j->sockets.stream_bytes;
    j->length=j->sockets.last_len;
    for(size_t k=0;k<j->length;k++)j->result[k]=j->sockets.last_reply[k];
    finish(j,j->sockets.delivered?"completed":"exited",0);
}

void net_apps_poll(void){
    for(unsigned i=0;i<NET_CLIENTS;i++)step_job(i);
    for(unsigned i=0;i<NET_CLIENTS;i++){
        struct net_job *j=&jobs[i];
        if(!j->live)continue;
        for(unsigned k=0;k<SOCKET_LIMIT;k++){
            struct app_socket *d=&j->sockets.descriptors[k];
            if(d->state==SOCK_QUEUED){
                if(!net_target_equal(d->peer,j->permit.peer)){
                    finish(j,"denied",0);break;
                }
                int rc=net_device_begin(d);
                if(rc<0){d->error=rc;d->state=SOCK_ERROR;}
            }
            if(d->state==SOCK_WAIT)j->state="waiting";
        }
    }
    net_device_poll();
}
