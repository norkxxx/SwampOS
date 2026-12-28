#include "editor.h"
static unsigned length(const char *s){unsigned i=0;while(s[i])i++;return i;}
static void copy(char *out,const char *in,unsigned n){while(n--)*out++=*in++;}
static void assign(char *out,const char *in){copy(out,in,length(in)+1);}
static int equal(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static struct document *active(struct editor *e){return &e->tabs[e->tab];}
static struct ed_buffer *buffer(struct editor *e){struct document *d=active(e);return d->versions+d->index;}
void editor_init(struct editor *e){
 for(size_t i=0;i<sizeof *e;i++)((unsigned char*)e)[i]=0;
 const char *names[]={"notes.txt","code.cpp","script.py","data.json"};
 unsigned lang[]={0,1,3,8};
 for(unsigned i=0;i<ED_TABS;i++){assign(e->tabs[i].path,names[i]);e->tabs[i].language=lang[i];}
}
static unsigned language(const char *name){
 const char *ext="";for(;*name;name++)if(*name=='.')ext=name+1;
 const char *suffix[]={"txt","cpp","c","py","js","rs","lua","asm","json","sh","h","hpp","s","bash"};
 unsigned ids[]={0,1,2,3,4,5,6,7,8,9,2,1,7,9};
 for(unsigned i=0;i<sizeof ids/sizeof *ids;i++)if(equal(suffix[i],ext))return ids[i];
 return 0;
}
static unsigned previous(const struct ed_buffer *b,unsigned p){
 if(p>=2&&b->data[p-1]=='\n'&&b->data[p-2]=='\r')return p-2;
 return npp_previous(b->data,p);
}
static unsigned next(const struct ed_buffer *b,unsigned p){
 if(p+1<b->len&&b->data[p]=='\r'&&b->data[p+1]=='\n')return p+2;
 return npp_next(b->data,p,b->len);
}
static int newline(char ch){return ch=='\r'||ch=='\n';}
static unsigned advance(unsigned col,char c){return c=='\t'?(col+4)&~3u:col+1;}
void editor_coord(const struct ed_buffer *b,unsigned *line,unsigned *col){
 unsigned y=0,x=0;
 for(unsigned p=0;p<b->cursor;p=next(b,p)){
  if(newline(b->data[p])){y++;x=0;}else x=advance(x,b->data[p]);
 }
 *line=y;*col=x;
}
unsigned editor_line(const struct ed_buffer *b,unsigned line){
 unsigned p=0;
 while(line&&p<b->len){if(newline(b->data[p]))line--;p=next(b,p);}
 return p;
}
unsigned editor_position(const struct ed_buffer *b,unsigned line,unsigned col){
 unsigned p=editor_line(b,line),x=0;
 while(p<b->len&&!newline(b->data[p])){
  x=advance(x,b->data[p]);if(x>col)break;p=next(b,p);
 }
 return p;
}
void editor_point(struct editor *e,unsigned line,unsigned col,int extend){
 struct ed_buffer *b=buffer(e);
 b->cursor=editor_position(b,line,col);if(!extend)b->anchor=b->cursor;
 e->field=e->group=e->status=0;
}
void editor_mirror(const struct editor *e,char *dst,unsigned *size){
 const struct ed_buffer *b=editor_buffer(e);
 unsigned n=b->len>512?512:b->len;
 while(n&&((unsigned char)b->data[n]&0xc0)==0x80)n--;
 copy(dst,b->data,n);dst[n]=0;*size=n;
}
static struct ed_buffer *revision(struct editor *e,unsigned group){
 struct document *d=active(e);struct ed_buffer *b=buffer(e);
 if(!group||e->group!=group){
  d->index=(d->index+1)%ED_VERSIONS;
  struct ed_buffer *dest=buffer(e);
  copy(dest->data,b->data,b->len+1);dest->len=b->len;b=dest;
  if(d->undo<ED_VERSIONS-1)d->undo++;
  d->redo=0;
 }
 e->group=group;b->revision=++d->serial;
 return b;
}
static int replace(struct editor *e,unsigned lo,unsigned hi,const char *text,unsigned n,unsigned group){
 const struct ed_buffer *old=buffer(e);
 if(old->len-(hi-lo)+n>RAMFS_BYTES){e->status=ED_FULL;return 0;}
 if(lo==hi&&!n)return 0;
 struct ed_buffer *b=revision(e,group);
 if(lo+n>hi){
  for(unsigned i=b->len+1;i>hi;i--)b->data[i-1-hi+lo+n]=b->data[i-1];
 }else copy(b->data+lo+n,b->data+hi,b->len-hi+1);
 copy(b->data+lo,text,n);b->len=b->len-(hi-lo)+n;
 b->anchor=b->cursor=lo+n;return 1;
}
static int matches(const struct editor *e,const struct ed_buffer *b,unsigned p,unsigned n){
 return n&&p+n<=b->len&&npp_same(b->data+p,e->find,n,e->sensitive);
}
static void search(struct editor *e,int cmd){
 struct ed_buffer *b=buffer(e);
 unsigned n=length(e->find),m=length(e->replace);
 unsigned lo=b->cursor<b->anchor?b->cursor:b->anchor,hi=b->cursor+b->anchor-lo;
 if(!n){e->status=ED_EMPTY;return;}
 if(cmd==ED_ONCE&&hi-lo==n&&matches(e,b,lo,n)){
  if(replace(e,lo,hi,e->replace,m,0)){e->count=1;e->status=ED_REPLACED;}
  return;
 }
 if(cmd==ED_ALL){
  unsigned end=0;e->count=0;
  for(unsigned p=0;p<b->len;){
   int match=matches(e,b,p,n);
   unsigned bytes=match?m:1;
   if(end+bytes>RAMFS_BYTES){e->status=ED_FULL;e->count=0;return;}
   copy(e->scratch+end,match?e->replace:b->data+p,bytes);
   end+=bytes;p+=match?n:1;e->count+=match;
  }
  if(!e->count){e->status=ED_NO_MATCH;return;}
  replace(e,0,b->len,e->scratch,end,0);e->status=ED_REPLACED;return;
 }
 for(unsigned i=0;i<b->len;i++){
  unsigned p=(hi+i)%b->len;
  if(matches(e,b,p,n)){b->anchor=p;b->cursor=p+n;e->status=ED_MATCH;return;}
 }
 e->status=ED_NO_MATCH;
}
static int shortcut(int key){
 switch(key){
  case KEY_CTRL('a'):return ED_SELECT;
  case KEY_CTRL('c'):return ED_COPY;
  case KEY_CTRL('v'):return ED_PASTE;
  case KEY_CTRL('x'):return ED_CUT;
  case KEY_CTRL('z'):return ED_UNDO;
  case KEY_CTRL('y'):return ED_REDO;
  case KEY_CTRL('s'):return ED_SAVE;
  case KEY_CTRL('o'):return ED_OPEN_PATH;
  case KEY_CTRL('f'):return ED_FIND;
  case KEY_CTRL('h'):return ED_REPLACE;
  case KEY_CTRL('i'):return ED_INDENT;
  default:return key;
 }
}
int editor_input(struct editor *e,int key){
 struct document *d=active(e);struct ed_buffer *b=buffer(e);
 unsigned oldgroup=e->group;e->group=0;e->status=0;
 unsigned x,y,lo=b->cursor<b->anchor?b->cursor:b->anchor,hi=b->cursor+b->anchor-lo;
 int k=shortcut(key&~KEY_EXTEND);
 if(k>=ED_TAB&&k<ED_TAB+ED_TABS){e->tab=k-ED_TAB;e->field=0;return 0;}
 if(k==ED_AS||k==ED_OPEN_PATH){assign(e->name,d->path);e->field=k;return 0;}
 if(k==ED_CANCEL||k==27){e->field=0;return 0;}
 if(k==ED_FIND||k==ED_REPLACE){e->field=k;return 0;}
 if(k==ED_CASE){e->sensitive^=1;return 0;}
 if(k==ED_ALL||k==ED_ONCE||k==ED_NEXT){search(e,k);return 0;}
 if(k==ED_SAVE)return e->field==ED_AS?20:1;
 if(k==ED_RELOAD)return 2;
 if(e->field&&k==ED_ACCEPT)return e->field==ED_AS?20:21;
 if(e->field&&k<ED_FIND){
  char *out=e->field==ED_FIND?e->find:e->field==ED_REPLACE?e->replace:e->name;
  unsigned n=length(out);
  if(k==8&&n)out[n-1]=0;
  if(k==KEY_DELETE)out[0]=0;
  if(k>=32&&k<=126&&n+1<RAMFS_NAME){out[n]=(char)k;out[n+1]=0;}
  if(k==10||k==13){
   if(e->field==ED_AS||e->field==ED_OPEN_PATH)return e->field==ED_AS?20:21;
   search(e,e->field==ED_FIND?ED_NEXT:ED_ONCE);
  }
  return 0;
 }
 if(k==ED_LANGUAGE){d->language=(d->language+1)%10;return 0;}
 if(k==ED_UNDO||k==ED_REDO){
  if(k==ED_UNDO&&d->undo){d->undo--;d->redo++;d->index=(d->index+ED_VERSIONS-1)%ED_VERSIONS;}
  if(k==ED_REDO&&d->redo){d->undo++;d->redo--;d->index=(d->index+1)%ED_VERSIONS;}
  return 0;
 }
 if(k==ED_SELECT){b->anchor=0;b->cursor=b->len;return 0;}
 if(k==ED_COPY||k==ED_CUT){
  if(lo==hi)return 0;
  e->copied=hi-lo;copy(e->clip,b->data+lo,e->copied);
  if(k==ED_CUT)replace(e,lo,hi,"",0,0);
  e->status=ED_COPIED;return 0;
 }
 if(k==ED_PASTE){if(e->copied)replace(e,lo,hi,e->clip,e->copied,0);return 0;}
 if(k>=KEY_UP&&k<=KEY_END){
  editor_coord(b,&y,&x);
  if(k==KEY_LEFT)b->cursor=(key&KEY_EXTEND)||lo==hi?previous(b,b->cursor):lo;
  if(k==KEY_RIGHT)b->cursor=(key&KEY_EXTEND)||lo==hi?next(b,b->cursor):hi;
  if(k==KEY_HOME)b->cursor=editor_line(b,y);
  if(k==KEY_END)b->cursor=editor_position(b,y,~0u);
  if(k==KEY_UP&&y)b->cursor=editor_position(b,y-1,x);
  if(k==KEY_DOWN&&editor_position(b,y,~0u)<b->len)b->cursor=editor_position(b,y+1,x);
  if(!(key&KEY_EXTEND))b->anchor=b->cursor;
  return 0;
 }
 if(lo==hi)e->group=oldgroup;
 if(k==8||k==KEY_DELETE){
  if(lo==hi){if(k==8)lo=previous(b,lo);else hi=next(b,hi);}
  replace(e,lo,hi,"",0,k==8?2:3);
 }else if(k=='\n'||k=='\r'){
  unsigned start=lo;
  while(start&&!newline(b->data[start-1]))start--;
  unsigned n=0;if(d->crlf)e->scratch[n++]='\r';
  e->scratch[n++]='\n';
  if(e->indent)while(start<lo&&n<RAMFS_BYTES&&(b->data[start]==' '||b->data[start]=='\t'))
   e->scratch[n++]=b->data[start++];
  replace(e,lo,hi,e->scratch,n,0);
 }
 else if(k==ED_INDENT)replace(e,lo,hi,"\t",1,0);
 else if(k>=32&&k<=126){char c=(char)k;replace(e,lo,hi,&c,1,1);}
 return 0;
}
void editor_moved(struct editor *e,const char *from,const char *to){
 for(unsigned i=0;i<ED_TABS;i++){
  struct document *d=&e->tabs[i];
  if(d->bound&&equal(d->path,from)){assign(d->path,to);d->language=language(to);}
 }
}
/* A changed external file must be reloaded or saved under a new name. */
void editor_io(struct editor *e,struct ramfs *fs,unsigned op,const char *external){
 struct document *d=active(e);struct ed_buffer *b=buffer(e);
 unsigned last=e->status;e->group=0;
 int save=op==1||op==20;
 const char *path=external?external:op==20||op==21?e->name:d->path;
 if(!path||!*path||length(path)>=RAMFS_NAME){e->status=ED_BAD_NAME;return;}
 int same=equal(path,d->path);
 if(external&&same&&d->bound){e->field=e->status=0;return;}
 for(unsigned i=0;i<ED_TABS;i++){
  const struct document *other=e->tabs+i;
  if(i==e->tab||!equal(path,other->path)||(!other->bound&&!other->serial))continue;
  if(save){e->status=ED_IN_USE;return;}
  e->tab=i;e->status=e->field=0;return;
 }
 size_t n=0;int result=ramfs_read(fs,path,e->scratch,RAMFS_BYTES,&n);
 if(result!=RAMFS_OK&&result!=RAMFS_NOT_FOUND){e->status=ED_BAD_NAME;return;}
 if(save){
  if(result==RAMFS_OK&&(!same||!d->bound||n!=d->original_len||!npp_same(d->original,e->scratch,n,1))){
   e->status=ED_CONFLICT;return;
  }
  if(result!=RAMFS_OK&&d->bound&&same){e->status=ED_CONFLICT;return;}
  int r=ramfs_write(fs,path,b->data,b->len);
  if(r){e->status=r==RAMFS_FULL?ED_FULL:ED_BAD_NAME;return;}
  d->saved=b->revision;e->status=ED_SAVED;
 }else{
  if(result){e->status=ED_MISSING;return;}
  if(!npp_valid_text(e->scratch,n)){e->status=ED_NOT_TEXT;return;}
  if(external&&!same&&(d->bound||d->serial)){
   for(unsigned i=0;i<ED_TABS;i++)if(!e->tabs[i].bound&&!e->tabs[i].serial&&equal(path,e->tabs[i].path)){
    e->tab=i;d=active(e);b=buffer(e);same=1;break;
   }
   if(!same)for(unsigned i=0;i<ED_TABS;i++)if(!e->tabs[i].bound&&!e->tabs[i].serial){
    e->tab=i;d=active(e);b=buffer(e);break;
   }
   if(!same&&(d->bound||d->serial)){e->status=ED_IN_USE;return;}
  }
  if(b->revision!=d->saved){
   if(!same){e->status=ED_IN_USE;return;}
   if(last!=ED_CONFIRM){e->status=ED_CONFIRM;return;}
  }
  d->index=d->undo=d->redo=d->serial=d->saved=d->crlf=0;b=buffer(e);
  copy(b->data,e->scratch,n);b->data[n]=0;b->len=n;b->cursor=b->anchor=b->revision=0;
  for(unsigned i=1;i<n;i++)if(b->data[i]=='\n'){d->crlf=b->data[i-1]=='\r';break;}
  e->status=ED_LOADED;
 }
 if(!same||!save)d->language=language(path);
 if(!same)assign(d->path,path);
 d->bound=1;d->original_len=b->len;copy(d->original,b->data,b->len+1);
 e->field=0;
}
