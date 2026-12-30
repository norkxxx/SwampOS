/* Files / Apps uses the same geometry to render and hit-test every control. */
static void apps_panel(struct panel *v,const struct wm_state *w,const struct live_state *d){
 static const char *const names[CATALOG_COUNT]={"Base data","Hello","Linux CLI","Windows CLI","Darwin CLI","Word count"};
 static const char *const platform[CATALOG_COUNT]={"Shared data","SwampOS ELF","Static ELF64","PE32+ console","Mach-O x64","Linux stdin"};
 unsigned current=w->app_row;
 int width=v->r.w,h=v->r.h;
 int x=tool(v,9,48,"Files",APP_BACK,0);
 x=tool(v,x,51,"Verify",APP_ACTION+CA_VERIFY,0);
 if(current&&w->app_version[current]){
  x=tool(v,x,43,"Run",APP_ACTION+CA_RUN,1);
  x=tool(v,x,67,w->app_granted[current]?"Revoke":"Grant I/O",APP_ACTION+(w->app_granted[current]?CA_REVOKE:CA_GRANT),0);
 }
 if(current==1&&w->app_version[current]&&w->app_version[current][2]=='0')
  x=tool(v,x,55,"Update",APP_ACTION+CA_UPDATE,0);
 if(x+70<=width-10)tool(v,width-80,70,"Rollback",APP_ACTION+CA_ROLLBACK,0);
 label(v,15,53,98,"Offline apps",v->muted);
 label(v,124,53,91,"Format",v->muted);
 label(v,228,53,76,"Installed",v->muted);
 if(width>380)label(v,314,53,width-330,"Console",v->muted);
 int step=clamp((h-118)/(int)CATALOG_COUNT,15,28);
 for(unsigned i=0;i<CATALOG_COUNT;i++){
  int y=68+step*(int)i;
  int top=y+(step-10)/2;
  tile(v,9,y,width-18,step-1,i==current?v->accent:v->muted,i==current?58:16);
  label(v,15,top,102,names[i],i==current?v->accent:v->ink);
  label(v,124,top,97,platform[i],v->muted);
  label(v,228,top,77,w->app_version[i]?w->app_version[i]:"Available",w->app_version[i]?v->accent:v->muted);
  if(width>380)label(v,314,top,width-330,i&&w->app_version[i]?(w->app_granted[i]?"Allowed":"Off"):"-",v->muted);
  if(hit((struct wm_rect){9,y,width-18,step-1},v->x,v->y))v->command=APP_ROW+i;
 }
 int y=h-48;
 if(w->app_confirm){
  label(v,14,y+5,width-173,w->app_confirm==CA_REMOVE+1?"Remove selected package?":
    w->app_confirm==CA_GRANT+1?"Allow console output?":w->app_confirm==CA_ROLLBACK+1?"Restore previous set?":
    w->app_confirm==CA_UPDATE+1?"Update and reset access?":"Install with dependencies?",v->ink);
  button(v,width-149,y,66,21,"Cancel",APP_CANCEL,0);
  button(v,width-78,y,68,21,"Confirm",APP_ACCEPT,1);
 }else{
  label(v,14,y+5,68,"Live RAM",v->muted);
  label(v,84,y+5,74,"Revision",v->muted);value(v,148,y+5,40,w->app_revision,v->accent);
  if(w->app_result>=0){
   label(v,186,y+5,35,"Exit",v->muted);value(v,220,y+5,39,(unsigned)w->app_result,v->ink);
  }
  int installed=!!w->app_version[current];
  button(v,width-89,y,79,21,installed?"Remove":"Install",APP_ACTION+(installed?CA_REMOVE:CA_ADD),installed?2:1);
 }
 footer(v,w->app_note?w->app_note:d->admin?"Signed packages   /   Changes last until reboot":"Verify or run apps. Use su in Terminal to make changes.");
}
