#include "../kernel/live_auth.h"
#include "../kernel/pmm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct live_auth a;
static uint64_t now=400;
static void type(const char *s){while(*s)auth_key(&a,*s++,now);}
static enum auth_event enter(const char *s){type(s);return auth_key(&a,13,now);}
static void clean(void){
 for(unsigned i=0;i<sizeof a.secret;i++)assert(!a.secret[i]);
 assert(!a.view.count);
}
int main(void){
 assert(!auth_locked(&a)&&!auth_su(&a));
 auth_lock(&a);
 for(unsigned i=0;i<3;i++){
  assert(enter(i?"swamp":"root")==AUTH_ASK);
  assert(enter(i?"password!":"password")==AUTH_DENY);
  clean();assert(auth_locked(&a));
 }
 assert(a.view.delayed&&auth_key(&a,'s',now)==AUTH_WAIT&&!auth_tick(&a,699));
 now=700;assert(auth_tick(&a,now)&&!a.view.delayed);
 type("swamq\bp");assert(auth_key(&a,9,now)==AUTH_ASK);
 assert(enter("password")==AUTH_ENTER&&a.phase==AUTH_USER);
 clean();
 assert(auth_su(&a));type("abc");assert(auth_key(&a,27,now)==AUTH_CANCEL&&a.phase==AUTH_USER);clean();
 assert(auth_su(&a));assert(enter("Password")==AUTH_DENY&&a.phase==AUTH_USER);clean();
 assert(auth_su(&a));assert(enter("password")==AUTH_ELEVATE&&a.phase==AUTH_ROOT);clean();
 auth_drop(&a);assert(a.phase==AUTH_USER);
 assert(auth_su(&a));type("password");auth_lock(&a);clean();
 assert(enter("swamp")==AUTH_ASK);type("password");assert(auth_key(&a,9,now)==AUTH_RESET);
 assert(!strcmp(a.view.user,"swamp")&&a.view.count==5&&a.phase==AUTH_NAME);
 for(unsigned i=0;i<sizeof a.secret;i++)assert(!a.secret[i]);
 auth_lock(&a);clean();
 assert(enter("swamp")==AUTH_ASK);type("password");for(int i=0;i<5000;i++)auth_key(&a,'x',now);
 assert(a.view.count==sizeof a.secret&&enter("")==AUTH_DENY);clean();
 const char *shell[]={"su","su -","su root","su - root","sudo -i","sudo -s","fa","fark","su - fa","Admin-Priv","admin-priv",0};
 const char *once[]={"sudo id","sudo -u root id","sudo -- id","fa id","fark id","Admin-Priv id",0};
 const char *target=0;
 for(unsigned i=0;shell[i];i++)assert(auth_parse(shell[i],&target)==ELEVATE_SHELL&&!target);
 for(unsigned i=0;once[i];i++)assert(auth_parse(once[i],&target)==ELEVATE_ONCE&&!strcmp(target,"id"));
 assert(auth_parse("sudo -u guest halt",&target)==ELEVATE_INVALID);
 assert(auth_parse("sudo su",&target)==ELEVATE_INVALID);
 assert(auth_parse("su user",&target)==ELEVATE_INVALID);
 assert(auth_parse("sudoer",&target)==ELEVATE_NONE);
 const char *priv[]={"guard-set a 1","guard-reset a","vpn-lock off","vpn-lock on","vpn-dns block","vpn-dns direct","vpn-dns required","net-route a direct","net-vbox on","net-allow a","usb-start","persist-mount","write /persist/note hi","umount","halt",0};
 for(unsigned i=0;priv[i];i++)assert(auth_admin_command(priv[i]));
 assert(!auth_admin_command("vpn-dns")&&!auth_admin_command("vpn-lock")&&!auth_admin_command("netstat")&&!auth_admin_command("guard-list"));
 struct pmm pool;struct e820_entry map[]={{0,PHYS_LIMIT,1,1},{0x500000,0x100000,2,1}};
 assert(pmm_init(&pool,map,2,0x400000));unsigned count=pool.free;
 uint64_t run=pmm_keep_run(&pool,512);
 assert(run==0x600000&&pool.free==count-512&&!pmm_release(&pool,run));
 assert(!pmm_keep_run(&pool,4097)&&pool.free==count-512);
 puts("PASS: public Live login, input erasure, delay, exit, aliases, policy and reserved frame runs");
}
