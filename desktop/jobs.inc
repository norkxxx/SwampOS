/* A row is transient. A selection, confirmation and open menu belong to a PID. */
#include "../kernel/process.h"
enum job_command {
 JOB_SORT_PID=900,JOB_SORT_NAME,JOB_SORT_STEPS,JOB_SORT_STATE,JOB_DETAILS,
 JOB_TOGGLE,JOB_STOP,JOB_LIST,JOB_FILTER,JOB_ROW
};
static int job_index(const struct wm_state *w,uint64_t pid){
 if(pid)for(unsigned i=0;i<w->job_count&&i<JOB_LIMIT;i++)if(w->jobs[i].pid==pid)return (int)i;
 return -1;
}
static int job_compare(const struct job_info *a,const struct job_info *b,unsigned key){
 if(key==JOB_SORT_NAME){
  const char *x=a->name,*y=b->name;
  while(*x&&*x==*y){x++;y++;}
  if(*x!=*y)return *x>*y?1:-1;
 }
 if(key==JOB_SORT_STATE&&a->paused!=b->paused)return a->paused?1:-1;
 if(key==JOB_SORT_STEPS&&a->steps!=b->steps)return a->steps>b->steps?1:-1;
 return a->pid==b->pid?0:a->pid>b->pid?1:-1;
}
struct job_order {unsigned n,index[JOB_LIMIT];};
static struct job_order job_order(const struct wm_state *w){
 struct job_order order={0};
 for(unsigned i=0;i<w->job_count&&i<JOB_LIMIT;i++){
  const struct job_info *job=w->jobs+i;
  if(w->job_filter&&job->net+1!=w->job_filter)continue;
  unsigned j=order.n++;
  while(j){
   int result=job_compare(job,w->jobs+order.index[j-1],w->job_sort);
   if(w->job_reverse?result<=0:result>=0)break;
   order.index[j]=order.index[j-1];j--;
  }
  order.index[j]=i;
 }
 return order;
}
static void job_select(struct wm_state *w,uint64_t pid,int details){
 if(pid!=w->job_selected){
  w->job_selected=pid;w->confirm=0;w->job_status=0;
  w->sample_count=w->sample_steps=w->sample_tick=0;
 }
 w->details=details;w->windows_tab=0;
}
static void job_step(struct wm_state *w,int dir){
 struct job_order o=job_order(w);if(!o.n)return;
 unsigned at=dir>0?0:o.n-1;
 for(unsigned i=0;i<o.n;i++)if(w->jobs[o.index[i]].pid==w->job_selected){
  at=(i+o.n+dir)%o.n;break;
 }
 job_select(w,w->jobs[o.index[at]].pid,w->details);
}
void wm_job_update(struct wm_state *w,uint64_t tick){
 int index=job_index(w,w->job_selected);
 if(job_index(w,w->confirm)<0)w->confirm=0;
 if(index<0){
  if(w->job_selected&&w->popup.app==3)w->popup.kind=w->popup_row=0;
  if(w->details&&w->job_status!=JOB_END)w->job_status=1;
  w->details=0;w->job_selected=0;w->sample_count=0;return;
 }
 if(w->sample_count&&tick-w->sample_tick<100)return;
 unsigned steps=w->jobs[index].steps;
 if(!w->sample_count){w->samples[0]=0;w->sample_count=1;}
 else{
  if(w->sample_count==JOB_SAMPLES){
   for(unsigned j=1;j<JOB_SAMPLES;j++)w->samples[j-1]=w->samples[j];
   w->sample_count--;
  }
  w->samples[w->sample_count++]=steps>w->sample_steps?steps-w->sample_steps:0;
 }
 w->sample_steps=steps;w->sample_tick=tick;
}
static void process_command(struct wm_state *w,int cmd){
 if(cmd>=JOB_SORT_PID&&cmd<=JOB_SORT_STATE){
  w->job_reverse=w->job_sort==(unsigned)cmd?!w->job_reverse:cmd==JOB_SORT_STEPS;
  w->job_sort=cmd;w->confirm=0;return;
 }
 if(cmd==JOB_LIST){w->details=0;w->windows_tab=0;w->confirm=0;return;}
 if(cmd==JOB_FILTER){
  w->job_filter=(w->job_filter+1)%3;job_select(w,0,0);w->confirm=0;return;
 }
 if(cmd>=JOB_ROW&&cmd<JOB_ROW+(int)JOB_LIMIT){
  unsigned i=cmd-JOB_ROW;
  if(i<w->job_count)job_select(w,w->jobs[i].pid,1);
  return;
 }
 int index=job_index(w,w->job_selected);
 if(index<0){
  w->job_status=1;w->confirm=0;w->details=0;return;
 }
 if(cmd==JOB_DETAILS){w->confirm=0;w->details=1;w->windows_tab=0;return;}
 const struct job_info *job=w->jobs+index;
 if(cmd==JOB_STOP&&w->confirm!=job->pid){w->confirm=job->pid;return;}
 if(cmd!=JOB_STOP&&cmd!=JOB_TOGGLE)return;
 w->target=job->pid;
 w->action=cmd==JOB_STOP?JOB_END:job->paused?JOB_RESUME:JOB_PAUSE;
 w->confirm=0;
}
static uint64_t job_hit(const struct wm_state *w,int x,int y){
 if(w->windows_tab)return 0;
 struct wm_rect r=w->windows[3].rect;
 if(w->details)return w->job_selected;
 int height=(r.h-132)/4;
 if(height<1||y<r.y+108||x<r.x+9||x>=r.x+r.w-9)return 0;
 unsigned at=(y-r.y-108)/height;
 struct job_order order=job_order(w);
 return at<order.n?w->jobs[order.index[at]].pid:0;
}
