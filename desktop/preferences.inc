/* Only display preferences can cross this boundary. Do not copy the live
 * window state, any pointers, credentials, capabilities or pending actions. */
int wm_preferences(struct wm_state *w,struct ramfs *fs,int save){
 unsigned char bytes[8+PREF_COUNT+1+WM_COUNT+6]={'S','W','U','I',2,WM_COUNT,PREF_COUNT,0};
 size_t n=0;
 if(save){
  for(int i=0;i<PREF_COUNT;i++)bytes[8+i]=w->opts.val[i];
  bytes[8+WIN_OPACITY]=w->tools.solid?0:w->opts.val[WIN_OPACITY]?w->opts.val[WIN_OPACITY]:1;
  unsigned i=8+PREF_COUNT;
  bytes[i++]=w->opts.count;
  for(unsigned j=0;j<WM_COUNT;j++)bytes[i++]=w->opts.pins[j];
  bytes[i++]=w->tools.theme;bytes[i++]=w->tools.motion;
  bytes[i++]=w->tools.font_size;bytes[i++]=w->tools.icon;
  bytes[i++]=w->zoom?w->zoom:4;bytes[i]=0;
  return !ramfs_write(fs,"desktop.cfg",bytes,sizeof bytes);
 }
 unsigned char input[sizeof bytes];
 if(ramfs_read(fs,"desktop.cfg",input,sizeof input,&n)||n<8)return 0;
 unsigned opts=input[4]==1?18:PREF_COUNT;
 if((input[4]!=1&&input[4]!=2)||input[6]!=opts||n!=8+opts+1+WM_COUNT+6)return 0;
 for(unsigned i=0;i<8;i++)if(i!=4&&i!=6&&input[i]!=bytes[i])return 0;
 struct desktop_options draft={0};
 for(unsigned i=opts;i<PREF_COUNT;i++)draft.val[i]=pref[i].initial;
 for(unsigned i=0;i<opts;i++){
  unsigned value=input[8+i];
  if(value>2||!pref[i].values[value])return 0;
  draft.val[i]=value;
 }
 unsigned i=8+opts,mask=0;
 draft.count=input[i++];
 if(draft.count>WM_COUNT)return 0;
 for(unsigned j=0;j<WM_COUNT;j++){
  unsigned id=input[i++];
  if(j>=draft.count)continue;
  if(id>=WM_COUNT||(mask&(1u<<id)))return 0;
  draft.pins[j]=id;mask|=1u<<id;
 }
 int theme=input[i++],motion=input[i++],font=input[i++],icon=input[i++],zoom=input[i++];
 if((unsigned)theme>=UI_THEMES||motion>1||font<14||font>25||icon<20||icon>32||icon%4||zoom<2||zoom>6||input[i])return 0;
 w->opts=draft;configure_apps(w);w->tools.theme=theme;w->tools.motion=motion;
 w->tools.solid=!draft.val[WIN_OPACITY];w->tools.font_size=font;w->tools.icon=icon;
 wm_zoom(w,clamp(zoom,2,w->limit));w->tip=w->popup.kind=0;w->revision++;
 return 1;
}
static void pref_button(struct painter*p,int x,int y,int width,int h,const char*name,int selected){
 const struct palette *a=p->p;
 ui_fill(p,x,y,width,h,3,selected?a->accent:a->edge,selected?256:105);
 ui_label(p,x+2,y+(h-9)/2,width-4,name,UI_BODY,15,selected?a->night:ui_ink(a),1);
}
static unsigned network_choice(int row,int col){
 int mode=VPN_DIRECT-col;
 if(row==0)return col?NET_UI_OFF:NET_UI_ON;
 if(row==1)return col?NET_LOCK_ENABLE:NET_LOCK_DISABLE;
 return row==2?NET_DNS_BASE+mode:NET_ROUTE_BASE+3*(row-3)+mode;
}

static void peer_open(struct wm_state *w,const struct live_state *d,unsigned index){
 if(index>=NET_RULE_CLIENTS||d->network.route[index]<0)return;
 w->peer=(struct peer_editor){.client=index+1,.revision=d->network.revision};
 w->net_cursor=0;w->dirty=1;
}

static int peer_key(struct wm_state *w,const struct live_state *d,int key){
 struct peer_editor *e=&w->peer;
 if(key==27){*e=(struct peer_editor){0};return 1;}
 if(key==9)return 0;
 if(!d->admin)return 1;
 if(key==10||key==13){w->action=NET_SAVE_PEER;return 1;}
 if(key=='r'||key=='R'){w->action=NET_DROP_PEER;return 1;}
 if(key==8||key==127){if(e->length)e->length--;}
 else if(key=='c'||key=='C')e->length=0;
 else if((key>='0'&&key<='9')||key=='.'||key==' '||key==':'){
  if(e->length+1>=sizeof e->address){e->result=PEER_TOOLONG;return 1;}
  e->address[e->length++]=key==':'?' ':key;
 }else return 1;
 e->address[e->length]=0;e->result=PEER_DRAFT;
 return 1;
}

static int peer_hit(struct wm_state *w,const struct live_state *d,int x,int y,int width){
 if(y>=55&&y<76&&x>=13&&x<76){w->peer=(struct peer_editor){0};return 0;}
 if(!d->admin||y<180||y>=204||x<14)return 0;
 int step=(width-25)/3,k=(x-14)/step;
 if(k>2||(x-14)%step>=step-4)return 0;
 if(k==0){peer_key(w,d,'c');return 0;}
 return k==1?NET_DROP_PEER:NET_SAVE_PEER;
}

static void peer_page(struct painter *p,const struct live_state *d,
                      struct wm_rect r,const struct peer_editor *e){
 const char *const names[]={"UDP client","TCP client","Stream client","HTTP client"};
 if(!e->client||e->client>NET_RULE_CLIENTS)return;
 unsigned i=e->client-1;
 int x=r.x,y=r.y,w=r.w;
 const struct palette *a=p->p;
 uint32_t fg=ui_ink(a),muted=ui_muted(a);
 pref_button(p,x+13,y+55,63,21,"< Back",0);
 ui_label(p,x+88,y+61,w-110,names[i],UI_BODY,18,fg,0);
 ui_label(p,x+14,y+90,95,"Current grant",UI_BODY,15,muted,0);
 const struct net_target *t=d->network.peer+i;
 char current[32]="None";
 if(t->port){
  const char *s=t->protocol==SWP_TCP?"TCP ":"UDP ";
  for(int k=0;k<4;k++)current[k]=s[k];
  int end=4;
  for(int j=24;j>=0;j-=8){
   number(current+end,(t->ip>>j)&255);
   while(current[end])end++;
   current[end++]=j?'.':':';
  }
  number(current+end,t->port);
 }
 ui_label(p,x+116,y+90,w-134,current,UI_MONO,16,a->light,0);
 ui_label(p,x+14,y+118,w-28,i?"New TCP endpoint":"New UDP endpoint",UI_BODY,16,fg,0);
 ui_fill(p,x+13,y+135,w-27,30,4,a->edge,175);
 ui_fill(p,x+14,y+136,w-29,28,3,a->panel,256);
 ui_label(p,x+22,y+145,w-46,e->length?e->address:"IPv4 and port, e.g. 10.0.2.2 4242",UI_MONO,16,e->length?fg:muted,0);
 if(d->admin){
  int step=(w-25)/3;
  const char *const buttons[]={"Clear","Revoke","Apply"};
  for(int j=0;j<3;j++)pref_button(p,x+14+step*j,y+180,step-4,24,buttons[j],j==2);
 }
 const char *note=!d->admin?"Read only. Use su in Terminal to edit.":
   e->revision!=d->network.revision||e->result==PEER_STALE?"Policy changed. Go back and reopen this client.":
   e->result==PEER_DENIED?"Refused. Check Direct, DNS and SwampGuard.":
   e->result==PEER_TOOLONG?"Too long. Correct the value before saving.":
   e->result==PEER_INVALID?"Enter a valid IPv4 and port from 1 to 65535.":
   e->result==PEER_SAVED?"Grant applied. Lock and route checks still apply.":
   e->result==PEER_REMOVED?"Endpoint revoked.":"Apply replaces this client's current grant.";
 ui_label(p,x+14,y+215,w-28,note,UI_BODY,15,e->result>=PEER_INVALID?0xffba80:a->light,0);
 ui_label(p,x+14,y+r.h-20,w-28,d->admin?"Enter  Apply     R  Revoke     C  Clear     Esc  Back":"Esc  Back",UI_BODY,14,muted,0);
}

static int network_key(struct wm_state *w,const struct live_state *d,int k){
 if(w->settings_page==NET_SETTINGS_TAB&&w->peer.client)return peer_key(w,d,k);
 if(k=='v'||k=='V'){
  w->settings_page=w->settings_page==NET_SETTINGS_TAB?0:NET_SETTINGS_TAB;
  w->pref_status=0;
  w->net_cursor=w->settings_page?7+(VPN_DIRECT-d->network.dns):0;
  w->dirty=1;return 1;
 }
 if(w->settings_page!=NET_SETTINGS_TAB)return 0;
 int at=w->net_cursor?(int)w->net_cursor-1:6;
 int row=at/3,col=at%3;
 if((k=='e'||k=='E')&&row>=3){peer_open(w,d,(unsigned)row-3);return 1;}
 if(k==KEY_DOWN||k=='j')row=(row+1)%7;
 else if(k==KEY_UP||k=='k')row=(row+6)%7;
 else if(k==KEY_LEFT||k=='h')col=(col+(row<2?1:2))%(row<2?2:3);
 else if(k==KEY_RIGHT||k=='l')col=(col+1)%(row<2?2:3);
 else if(k==10||k==13){
  if(w->net_cursor&&(row<3||(row<7&&d->network.route[row-3]>=0)))
   w->action=network_choice(row,col);
 }else return 0;
 if(row<2&&col>1)col=1;
 w->net_cursor=1+3*row+col;w->pref_status=0;w->dirty=1;
 return 1;
}

/* The paint and hit paths share this geometry. Every application has three
 * explicit route choices. The privilege check runs again in the kernel. */
static int network_page(struct painter *p,const struct live_state *d,
                        struct wm_rect r,int mx,int my,const struct wm_state *w){
 const char *const labels[]={"Adapter","VPN lock","DNS","UDP client","TCP client","Stream client","HTTP client"};
 const char *const modes[]={"Direct","VPN only","Block"};
 const struct net_summary *n=d?&d->network:0;
 if(r.w<352||r.h<262)return 0;
 for(int row=0;row<7;row++){
  int count=row<2?2:3,step=(r.w-139)/count;
  int y=row<3?52+row*26:149+(row-3)*23;
  int available=!n||row<3||n->route[row-3]>=0;
  if(p&&row>=3&&available){
   pref_button(p,r.x+12,r.y+y,105,20,labels[row],0);
   ui_label(p,r.x+103,r.y+y+5,12,">",UI_BODY,15,p->p->light,0);
  }else if(p)ui_label(p,r.x+14,r.y+y+5,108,labels[row],UI_BODY,16,ui_ink(p->p),0);
  if(!available){
   if(p)ui_label(p,r.x+126,r.y+y+5,r.w-140,"Volume unavailable",UI_BODY,15,ui_muted(p->p),0);
   continue;
  }
  for(int k=0;k<count;k++){
   int x=126+k*step,choice=VPN_DIRECT-k;

   if(!p){
    if(mx>=x&&mx<x+step-3&&my>=y&&my<y+20)return network_choice(row,k);
   }else{
    const char *name=row==0?(k?"Stop":"Enable"):row==1?(k?"On":"Off"):modes[k];
    int on=row==0?((!n->profile||n->blocked)==k):row==1?((int)n->locked==k):
           row==2?((int)n->dns==choice):n->route[row-3]==choice;
    pref_button(p,r.x+x,r.y+y,step-3,20,name,on);
    if(w->net_cursor==(unsigned)(1+3*row+k))
     ui_fill(p,r.x+x+4,r.y+y+17,step-11,2,1,on?p->p->night:p->p->light,255);
   }
  }
 }
 if(p){
  uint32_t muted=ui_muted(p->p);
  const char *hint=n->locked?"VPN lock blocks all direct traffic.":
                   "No tunnel connected. VPN only blocks traffic.";
  ui_label(p,r.x+14,r.y+130,r.w-28,hint,UI_BODY,15,p->p->light,0);
  ui_fill(p,r.x+14,r.y+143,r.w-28,1,0,p->p->edge,130);
  unsigned status=w->pref_status;
  const char *message=!d->admin?"Read only. Use su in Terminal to change policy.":
       status==2?"Change refused. Check the profile and volume.":
       status==1?"Applied for this boot. Direct routes still need grants.":
       "Select a client name or press E to edit its grant.";
  ui_label(p,r.x+14,r.y+r.h-20,r.w-28,message,UI_BODY,15,
           status==2||d->denied?0xffba80:muted,0);
 }
 return 0;
}
static int preference_hit(struct wm_state *w,const struct live_state *d,int x,int y,int width,int h){
 int step=(width-16)/(NET_SETTINGS_TAB+1);
 w->pref_status=w->net_cursor=0;
 if(y>=26&&y<45&&x>=8&&x<8+(NET_SETTINGS_TAB+1)*step&&(x-8)%step<step-2){
  w->peer=(struct peer_editor){0};w->settings_page=(x-8)/step;return 0;
 }
 if(w->settings_page==NET_SETTINGS_TAB){
  if(w->peer.client)return peer_hit(w,d,x,y,width);
  if(x>=12&&x<117&&y>=149&&y<241&&(y-149)%23<20){
   peer_open(w,d,(y-149)/23);return 0;
  }
  return network_page(0,d,(struct wm_rect){0,0,width,h},x,y,w);
 }
 if(!w->settings_page)return y>=50?settings_hit(w,x,y,width):0;
 if(y>=h-29&&y<h-9&&x>=11&&x<233){
  int cmd=(x-11)/74;
  if(cmd==0)return PREF_SAVE;
  if(cmd==1)return PREF_LOAD;
  defaults(w);
  w->tools.theme=w->tools.motion=0;w->tools.font_size=17;w->tools.icon=24;
  wm_zoom(w,clamp(4,2,w->limit));w->pref_status=4;return 0;
 }
 if(w->settings_page==4){
  int cell=(width-20)/2;
  if(x>=11&&x<11+cell*2&&y>=77&&y<77+5*30){
   int local=(x-11)%cell,idx=(x-11)/cell*5+(y-77)/30;
   if(local>=cell-4||(y-77)%30>=26)return 0;
   int slot=pin_index(w,idx);
   if(slot>=0&&local>=cell-53){
    int dest=slot+(local<cell-29?-1:1);
    if(dest>=0&&dest<w->opts.count){
     w->opts.pins[slot]=w->opts.pins[dest];w->opts.pins[dest]=idx;w->revision++;
    }
   }else toggle_pin(w,idx);
  }
  return 0;
 }
 if(y>=54&&y<54+31*6&&(y-54)%31<25&&x>=139&&x<width-12){
  int i=(w->settings_page==5?ED_NUMBERS:6*(w->settings_page-1))+(y-54)/31;
  int choices=pref[i].values[2]?3:2;
  int size=(width-151)/choices,c=(x-139)/size;
  if(c<choices&&(x-139)%size<size-3){
   w->opts.val[i]=c;w->revision++;
   if(i==WIN_OPACITY)w->tools.solid=c==0;
   if(i==ED_AUTO_INDENT)w->editor.indent=c;
   if(i==DEFAULT_ART)w->art.enabled=c;
   if(i==DEFAULT_GRID)w->art.grid=c;
   if(i==FILE_SINGLE_CLICK)w->last_file=0;
  }
 }
 return 0;
}
static void preferences(struct painter *p,const struct wm_state *w,const struct live_state *d,
                        struct wm_rect r,int zoom,int limit){
 const char *tabs[]={r.w<435?"Look":"Appearance","Panel","Windows","Desktop","Pinned","Apps","Network"};
 int step=(r.w-16)/(NET_SETTINGS_TAB+1);
 for(int k=0;k<=NET_SETTINGS_TAB;k++)pref_button(p,r.x+8+k*step,r.y+26,step-2,19,tabs[k],w->settings_page==(unsigned)k);
 if(w->settings_page==NET_SETTINGS_TAB){
  if(w->peer.client)peer_page(p,d,r,&w->peer);
  else network_page(p,d,r,-1,-1,w);
  return;
 }
 if(!w->settings_page){settings(p,&w->tools,d,r,zoom,limit);return;}
 uint32_t fg=ui_ink(p->p),muted=ui_muted(p->p);
 if(w->settings_page==4){
  int cell=(r.w-20)/2;
  ui_text(p,r.x+13,r.y+55,r.w-26,"Choose apps to keep. Use the arrows to change their order.",muted);
  for(unsigned id=0;id<WM_COUNT;id++){
   int slot=pin_index(w,id);
   int x=r.x+11+id/5*cell,y=r.y+77+id%5*30;
   ui_fill(p,x,y,cell-4,26,3,slot<0?p->p->edge:p->p->accent,slot<0?85:55);
   ui_symbol(p,x+6,y+6,13,id,slot<0?muted:p->p->accent);
   ui_label(p,x+26,y+8,cell-99,names[id],UI_BODY,15,fg,0);
   if(slot>=0){
    char num[12];number(num,slot+1);ui_text(p,x+cell-70,y+8,16,num,p->p->accent);
    pref_button(p,x+cell-53,y+3,22,20,"<",0);
    pref_button(p,x+cell-29,y+3,22,20,">",0);
   }
  }
 }else for(int row=0;row<6;row++){
  int i=(w->settings_page==5?ED_NUMBERS:6*(w->settings_page-1))+row,y=r.y+54+row*31;
  int n=pref[i].values[2]?3:2,bw=(r.w-151)/n;
  ui_text(p,r.x+14,y+8,122,pref[i].label,fg);
  int selected=w->opts.val[i];
  if(i==WIN_OPACITY)selected=w->tools.solid?0:selected?selected:1;
  for(int k=0;k<n;k++)pref_button(p,r.x+139+k*bw,y,bw-3,25,pref[i].values[k],k==selected);
 }
 const char *commands[]={"Save to RAM","Load","Reset"};
 int y=r.y+r.h-29;
 for(int i=0;i<3;i++)pref_button(p,r.x+11+i*74,y,71,20,commands[i],0);
 const char *status[]={"Live session only","Saved desktop.cfg","Loaded desktop.cfg","File error","Defaults restored"};
 ui_label(p,r.x+238,y+5,r.w-252,status[w->pref_status],UI_BODY,14,muted,0);
}
