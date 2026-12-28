static void job_details(struct panel *v,const struct wm_state *w,const struct job_info *job){
 int width=v->r.w,h=v->r.h;
 tool(v,9,59,"Back",JOB_LIST,0);
 label(v,79,31,width-225,job->name,v->accent);
 tool(v,width-142,65,job->paused?"Resume":"Pause",JOB_TOGGLE,0);
 tool(v,width-72,62,w->confirm==job->pid?"Confirm":"End",JOB_STOP,2);
 int half=(width-22)/2;
 tile(v,9,51,half,41,v->accent,23);
 tile(v,13+half,51,half,41,v->accent,23);
 label(v,16,56,36,"PID",v->muted);
 value(v,45,56,half-47,job->pid,v->ink);
 label(v,16,73,half-15,job->net?"Network client":"Paint client",v->ink);
 label(v,21+half,56,half-16,job->paused?"Paused":"Running",job->paused?0xffbe83:v->accent);
 label(v,21+half,73,57,"Steps",v->muted);
 value(v,72+half,73,29,job->steps,v->ink);
 label(v,101+half,73,9,"/",v->muted);value(v,113+half,73,35,PROC_BUDGET,v->ink);
 tile(v,10,96,width-20,4,v->muted,48);
 int used=clamp(job->steps,0,PROC_BUDGET);
 if(used)tile(v,10,96,(width-20)*used/PROC_BUDGET,4,v->accent,225);
 label(v,13,108,width-26,"Steps since previous sample",v->muted);
 int base=h-42,chart=base-128;
 unsigned peak=0;
 for(unsigned i=0;i<w->sample_count;i++)if(w->samples[i]>peak)peak=w->samples[i];
 if(chart>4){
  tile(v,10,125,width-20,chart+4,v->muted,18);
  if(w->sample_count<2)label(v,17,132,width-34,"Waiting for a second sample",v->muted);
  else for(unsigned i=1;i<w->sample_count;i++){
   unsigned slot=JOB_SAMPLES-w->sample_count+i-1;
   int x=13+slot*(width-26)/(JOB_SAMPLES-1),end=13+(slot+1)*(width-26)/(JOB_SAMPLES-1);
   int high=clamp((uint64_t)chart*w->samples[i]/(peak?peak:1),1,chart);
   tile(v,x,base-high,end-x-2,high,w->samples[i]?v->accent:v->muted,225);
  }
 }
 label(v,13,h-36,71,"Last sample",v->muted);
 if(w->sample_count>=2)value(v,86,h-36,40,w->samples[w->sample_count-1],v->ink);
 else label(v,86,h-36,40,"...",v->muted);
 label(v,width-122,h-36,52,"Peak",v->muted);
 value(v,width-63,h-36,48,peak,v->ink);
 footer(v,w->confirm?"Confirm ends this PID. Escape cancels.":"Arrows    Select client        Space    Pause / resume        Esc    Back");
}
static void job_heading(struct panel *v,const struct wm_state *w,int x,int width,const char *s,int cmd){
 label(v,x,95,width-7,s,w->job_sort==(unsigned)cmd?v->accent:v->muted);
 if(w->job_sort==(unsigned)cmd)label(v,x+width-9,95,8,w->job_reverse?"v":"^",v->accent);
 if(!v->p&&hit((struct wm_rect){x,92,width,15},v->x,v->y))v->command=cmd;
}
