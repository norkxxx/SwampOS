#include "live_auth.h"
#include <stddef.h>

static void erase(void *data,size_t size){
 volatile unsigned char *p=data;
 while(size--)*p++=0;
}
static void reset_input(struct live_auth *a,enum auth_phase next){
 erase(a->secret,sizeof a->secret);
 erase(&a->view,sizeof a->view);
 a->phase=next;
}
void auth_lock(struct live_auth *a){
 reset_input(a,AUTH_NAME);
}
void auth_drop(struct live_auth *a){
 if(a->phase==AUTH_ROOT||a->phase==AUTH_SU)reset_input(a,AUTH_USER);
}
int auth_su(struct live_auth *a){
 if(a->phase!=AUTH_USER||a->retry_at)return 0;
 reset_input(a,AUTH_SU);
 return 1;
}
int auth_tick(struct live_auth *a,uint64_t now){
 if(!a->retry_at || now<a->retry_at)return 0;
 a->retry_at=0;a->view.delayed=0;
 return 1;
}
/* This verifier is for the publicly documented Live medium only. Compare
 * the complete padded field, including length. No password is persisted. */
static int accepted(const struct live_auth *a){
 static const unsigned char live_demo[32]="password";
 unsigned diff=a->view.count^8u;
 for(unsigned i=0;i<sizeof live_demo;i++)diff|=a->secret[i]^live_demo[i];
 if(a->phase==AUTH_PASS){
  static const char user[17]="swamp";
  for(unsigned i=0;i<sizeof user;i++)diff|=(unsigned char)a->view.user[i]^user[i];
 }
 return diff==0;
}
enum auth_event auth_key(struct live_auth *a,int key,uint64_t now){
 if(!auth_locked(a)&&a->phase!=AUTH_SU)return AUTH_NONE;
 auth_tick(a,now);
 if(a->retry_at)return AUTH_WAIT;
 int su=a->phase==AUTH_SU,name=a->phase==AUTH_NAME;
 struct login_view *v=&a->view;
 if(key==27){
  reset_input(a,su?AUTH_USER:AUTH_NAME);
  return su?AUTH_CANCEL:AUTH_RESET;
 }
 if(key==10||key==13||(!su&&key==9)){
  if(name){
   if(!v->count)return AUTH_NONE;
   a->phase=AUTH_PASS;v->password=1;v->count=0;
   return AUTH_ASK;
  }
  if(key==9){
   erase(a->secret,sizeof a->secret);
   a->phase=AUTH_NAME;v->password=0;v->count=0;
   while(v->count<sizeof v->user-1&&v->user[v->count])v->count++;
   return AUTH_RESET;
  }
  int ok=accepted(a);
  reset_input(a,su?AUTH_USER:AUTH_NAME);
  if(!ok){
   v->denied=1;
   if(++a->failures>=3){a->retry_at=now+300;v->delayed=1;a->failures=0;}
   return AUTH_DENY;
  }
  a->failures=0;
  a->phase=su?AUTH_ROOT:AUTH_USER;
  return su?AUTH_ELEVATE:AUTH_ENTER;
 }
 unsigned char *field=name?(unsigned char *)v->user:a->secret;
 if(key==8||key==127){
  if(!v->count)return AUTH_NONE;
  field[--v->count]=0;
 }else if(key>=32&&key<=126&&v->count<(name?sizeof v->user-1:sizeof a->secret)){
  field[v->count++]=(unsigned char)key;
 }else return AUTH_NONE;
 v->denied=0;
 return AUTH_FIELD;
}
static int word(const char *s,const char *pattern){
 while(*pattern)if(*s++!=*pattern++)return 0;
 return !*s||*s==' ';
}
int auth_admin_command(const char *s){
 static const char *const admin[]={
  "halt","usb-start","usb-stop","mount-live","mount-gpt","umount",
  "persist-mount","persist-umount","write /persist/note",
  "guard-set","guard-reset","net-vbox","net-on","net-off","net-allow",
  "net-revoke","net-route","netlab","vpn-lock on","vpn-lock off",
  "vpn-dns direct","vpn-dns required","vpn-dns block"
 };
 for(unsigned i=0;i<sizeof admin/sizeof admin[0];i++)if(word(s,admin[i]))return 1;
 return 0;
}
static int same(const char *s,const char *pattern){
 while(*pattern)if(*s++!=*pattern++)return 0;
 return !*s;
}
enum elevation auth_parse(const char *s,const char **target){
 *target=0;
 int su=word(s,"su"),sudo=word(s,"sudo");
 if(!su&&!sudo&&!word(s,"fa")&&!word(s,"fark")&&!word(s,"Admin-Priv")&&!word(s,"admin-priv"))return ELEVATE_NONE;
 while(*s&&*s!=' ')s++;
 while(*s==' ')s++;
 if(!*s)return ELEVATE_SHELL;
 if(su)return same(s,"root")||same(s,"-")||same(s,"- root")||same(s,"- fa")||same(s,"- fark")?ELEVATE_SHELL:ELEVATE_INVALID;
 if(sudo&&(same(s,"-i")||same(s,"-s")))return ELEVATE_SHELL;
 if(sudo&&word(s,"-u root")){s+=7;while(*s==' ')s++;}
 if(sudo&&word(s,"--")){s+=2;while(*s==' ')s++;}
 if(!*s||*s=='-'||word(s,"su")||word(s,"sudo")||word(s,"fa")||word(s,"fark")||
    word(s,"Admin-Priv")||word(s,"admin-priv")||word(s,"lock")||word(s,"exit")||word(s,"logout"))return ELEVATE_INVALID;
 *target=s;
 return ELEVATE_ONCE;
}
