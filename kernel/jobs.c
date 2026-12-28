#include "jobs.h"
#include "user.h"
#include "live.h"
_Static_assert(JOB_LIMIT==GUI_CLIENTS+NET_CLIENTS,"job table size");
extern void console_number(uint64_t);
extern void console_write(const char *,size_t);
static void say(const char*s){size_t n=0;while(s[n])n++;console_write(s,n);}

unsigned jobs_snapshot(struct job_info *out){
 unsigned n=0;
 for(unsigned slot=0;slot<JOB_LIMIT;slot++){
  if(!user_job_info(slot,out+n))continue;
  if(out[n].net){
   const char *path=net_job_name(slot-GUI_CLIENTS,out[n].pid);
   out[n].name=path?path:"network";
  }
  n++;
 }
 return n;
}
int jobs_control(uint64_t pid,unsigned action){
 if(action==JOB_PAUSE||action==JOB_RESUME)return user_job_pause(pid,action==JOB_PAUSE);
 if(!pid||action!=JOB_END)return 0;
 for(unsigned slot=0;slot<JOB_LIMIT;slot++){
  struct job_info job;
  if(!user_job_info(slot,&job)||pid!=job.pid)continue;
  if(job.net)return net_job_end(slot-GUI_CLIENTS,pid);
  user_gui_cancel(slot);
  return !user_gui_active(slot);
 }
 return 0;
}
static const char *match(const char *s,const char *word){
 while(*word)if(*s++!=*word++)return 0;
 return s;
}
int jobs_command(const char*s){
 const char *arg=match(s,"ps");
 if(arg&&!*arg){
  struct job_info list[JOB_LIMIT];
  unsigned n=jobs_snapshot(list);
  for(unsigned i=0;i<n;i++){
   say("pid=");console_number(list[i].pid);say(" ");say(list[i].name);
   say(list[i].paused?" paused":" running");say(" steps=");console_number(list[i].steps);say("\n");
  }
  say("Active clients: ");console_number(n);say("\n");return 1;
 }
 arg=match(s,"monitor");
 if(arg&&!*arg){
  if(!desktop_open(3))say("Monitor requires the windowed desktop.\n");
  return 1;
 }
 static const char *const verbs[]={"pause","resume","kill"};
 for(unsigned i=0;i<3;i++){
  arg=match(s,verbs[i]);
  if(!arg||(*arg&&*arg!=' '))continue;
  if(*arg)arg++;
  uint64_t pid=0;
  while(*arg>='0'&&*arg<='9'){
   unsigned digit=*arg-'0';
   if(pid>(UINT64_MAX-digit)/10)break;
   pid=pid*10+digit;arg++;
  }
  if(*arg||!pid)say("Expected a positive decimal PID. Use ps.\n");
  else if(!jobs_control(pid,JOB_PAUSE+i))say("No matching active client.\n");
  else say(i==0?"Client paused.\n":i==1?"Client resumed.\n":"Client stopped.\n");
  return 1;
 }
 return 0;
}
