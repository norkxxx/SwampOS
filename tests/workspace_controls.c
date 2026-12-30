#include "../desktop/window.h"
#include "../kernel/hardware.h"
#include "../drivers/usb/hid/boot_hid.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static struct wm_state w;
static struct live_state d;
static struct ramfs fs;
static void pointer(int x,int y,unsigned buttons){
 wm_mouse(&w,&d,640,360,x-w.mouse_x,y-w.mouse_y,buttons);
}
static void click(int x,int y,unsigned b){pointer(x,y,b);pointer(x,y,0);}
static void panel(void){
 wm_init(&w);live_init(&d);wm_display(&w,640,360);
 wm_mouse(&w,&d,640,360,0,0,0);
 assert(!w.opts.count&&!w.opts.val[LIGHT_SIDE]);
 click(40,350,2);assert(w.popup.kind&&w.popup.app==0);
 wm_key(&w,&d,KEY_DOWN);wm_key(&w,&d,13);
 assert(w.opts.count==1&&w.opts.pins[0]==0);
 wm_close(&w,0);click(40,350,1);assert(w.windows[0].open);
 click(61,350,1);assert(w.focus==0);
 wm_open(&w,2);click(61,350,2);assert(w.popup.app==2);
 click(w.popup.x+20,w.popup.y+26,1);assert(w.opts.count==2);
 w.opts.val[LIGHT_SIDE]=1;
 assert(wm_preferences(&w,&fs,1));
 wm_init(&w);wm_display(&w,640,360);
 assert(wm_preferences(&w,&fs,0)&&w.opts.count==2&&w.opts.val[LIGHT_SIDE]);
 unsigned char cfg[128];size_t n;
 assert(!ramfs_read(&fs,"desktop.cfg",cfg,sizeof cfg,&n));
 unsigned char old[128];
 memcpy(old,cfg,8+18);old[4]=1;old[6]=18;
 memcpy(old+8+18,cfg+8+PREF_COUNT,n-8-PREF_COUNT);
 assert(!ramfs_write(&fs,"desktop.cfg",old,n-PREF_COUNT+18));
 assert(wm_preferences(&w,&fs,0)&&w.opts.val[ED_AUTO_INDENT]&&!w.opts.val[FILE_SINGLE_CLICK]);
 cfg[10+PREF_COUNT]=cfg[9+PREF_COUNT];
 assert(!ramfs_write(&fs,"desktop.cfg",cfg,n));
 assert(!wm_preferences(&w,&fs,0)&&w.opts.pins[1]==2);
}
static void jobs(void){
 wm_init(&w);live_init(&d);wm_open(&w,3);
 wm_mouse(&w,&d,640,360,0,0,0);
 struct wm_rect r=w.windows[3].rect;
 w.jobs[0]=(struct job_info){.pid=45,.name="sample",.steps=7};
 w.jobs[1]=(struct job_info){.pid=16,.name="network",.steps=1,.net=1};
 w.job_count=2;
 click(r.x+80,r.y+116,1);
 assert(w.details&&w.job_selected==16);
 wm_job_update(&w,2);w.jobs[1].steps=10;wm_job_update(&w,102);
 assert(w.sample_count==2&&w.samples[1]==9);
 wm_key(&w,&d,27);assert(!w.details&&w.focus==3);
 click(r.x+r.w-200,r.y+100,1);
 click(r.x+80,r.y+116,2);
 assert(w.job_selected==16&&w.popup.kind);
 w.jobs[1].pid=75;wm_job_update(&w,202);
 assert(!w.popup.kind&&!w.job_selected&&!w.confirm&&!w.action);
 wm_key(&w,&d,KEY_DOWN);assert(w.job_selected==75);
 wm_key(&w,&d,KEY_DELETE);assert(w.confirm==75&&!w.action);
 wm_key(&w,&d,27);assert(!w.confirm&&!w.action);
 wm_key(&w,&d,' ');assert(w.action==JOB_PAUSE&&w.target==75);
 w.action=0;click(r.x+155,r.y+31,1);
 assert(w.job_filter==1&&!w.job_selected);
 wm_key(&w,&d,KEY_DOWN);assert(w.job_selected==45);
 wm_key(&w,&d,KEY_DELETE);w.jobs[0].pid=48;wm_job_update(&w,302);
 wm_key(&w,&d,KEY_DELETE);assert(!w.confirm&&!w.action);
}
static void filename(struct file_browser *b,const char *s){
 files_key(b,KEY_DELETE);while(*s)files_key(b,*s++);
}
static void file_operations(void){
 static struct audit_log audit;
 struct file_browser *b=&w.browser;
 wm_init(&w);live_init(&d);ramfs_init(&fs);
 assert(!ramfs_write(&fs,"name.txt","abc",3));
 tools_sync(&w.tools,&fs,&audit);
 assert(files_kind("name.txt",w.tools.bytes,w.tools.length)==FILE_TEXT);
 assert(files_kind("x",(const uint8_t*)"\x7f""ELF",4)==FILE_BINARY);
 files_begin(b,&w.tools,FILE_RENAME);filename(b,"renamed.txt");
 assert(!ramfs_write(&fs,"name.txt","def",3));
 assert(!files_commit(b,&fs)&&b->status==F_STALE);
 tools_sync(&w.tools,&fs,&audit);files_begin(b,&w.tools,FILE_COPY);
 filename(b,"name.txt");assert(!files_commit(b,&fs)&&b->status==F_EXISTS);
 filename(b,"../escape");assert(!files_commit(b,&fs)&&b->status==F_INVALID);
 filename(b,"copy.txt");assert(files_commit(b,&fs)&&ramfs_count(&fs)==2);
 tools_sync(&w.tools,&fs,&audit);files_refresh(b,&w.tools);tools_sync(&w.tools,&fs,&audit);
 assert(!strcmp(w.tools.names[w.tools.selected],"copy.txt"));
 files_begin(b,&w.tools,FILE_TRASH);
 assert(files_commit(b,&fs)&&b->count==1&&ramfs_count(&fs)==1);
 assert(!ramfs_write(&fs,"copy.txt","keep",4));
 files_begin(b,&w.tools,FILE_RESTORE);
 assert(!files_commit(b,&fs)&&b->status==F_EXISTS&&b->count==1);
 filename(b,"restored.txt");assert(files_commit(b,&fs)&&!b->count);
 char buf[10];size_t n;
 assert(!ramfs_read(&fs,"restored.txt",buf,sizeof buf,&n)&&n==3&&!memcmp(buf,"def",3));
 assert(!ramfs_read(&fs,"copy.txt",buf,sizeof buf,&n)&&n==4&&!memcmp(buf,"keep",4));
 files_begin(b,&w.tools,FILE_FOLDER);filename(b,"docs");assert(files_commit(b,&fs));
 files_begin(b,&w.tools,FILE_NEW);filename(b,"docs/empty");assert(files_commit(b,&fs));
 assert(!ramfs_read(&fs,"docs/empty",0,0,&n)&&!n);
 tools_directory(&w.tools,"docs");tools_sync(&w.tools,&fs,&audit);
 assert(w.tools.dir_count==1&&w.tools.count==1&&!strcmp(w.tools.names[0],"docs/empty"));
 tools_directory(&w.tools,"");
 tools_sync(&w.tools,&fs,&audit);files_refresh(b,&w.tools);tools_sync(&w.tools,&fs,&audit);
 files_begin(b,&w.tools,FILE_TRASH);assert(files_commit(b,&fs));
 files_begin(b,&w.tools,FILE_RESTORE);
 assert(!files_key(b,FILE_ERASE)&&b->confirm);
 assert(!files_key(b,27)&&!b->confirm&&b->count==1);
 files_begin(b,&w.tools,FILE_RESTORE);files_key(b,FILE_ERASE);
 assert(files_key(b,FILE_ERASE)==TRANSFER_FILES&&files_commit(b,&fs)&&!b->count);
 wm_open(&w,TOOL_RAM);wm_mouse(&w,&d,640,360,0,0,0);tools_sync(&w.tools,&fs,&audit);
 struct wm_rect r=w.windows[TOOL_RAM].rect;
 w.pointer_tick=100;click(r.x+50,r.y+75,1);assert(!w.action);
 w.pointer_tick=115;click(r.x+50,r.y+75,1);assert(w.action==FILE_OPEN);w.action=0;
}
static void type(struct editor *e,const char *s){while(*s)editor_input(e,*s++);}
static void editor(void){
 struct editor *e=&w.editor;editor_init(e);ramfs_init(&fs);
 assert(npp_keyword(1,"constexpr",9)&&npp_keyword(3,"return",6));
 assert(!npp_valid_text("\xc0\x80",2)&&!npp_valid_text("\xed\xa0\x80",3));
 assert(!npp_valid_text("\xe2\x82",2)&&!npp_valid_text("\xf4\x90\x80\x80",4));
 const char src[]="aя" "\r\n" "UTF-8";size_t n=sizeof src-1;
 assert(!ramfs_write(&fs,"a.cpp",src,n));
 editor_io(e,&fs,22,"a.cpp");
 assert(e->status==ED_LOADED&&e->tabs[0].language==1&&e->tabs[0].crlf);
 editor_input(e,KEY_END);assert(editor_buffer(e)->cursor==3);
 editor_input(e,KEY_EXTEND|KEY_LEFT);editor_input(e,KEY_CTRL('c'));
 assert(e->copied==2&&!memcmp(e->clip,"я",2));
 editor_input(e,8);assert(!strcmp(editor_buffer(e)->data,"a\r\nUTF-8"));
 editor_input(e,ED_UNDO);assert(!strcmp(editor_buffer(e)->data,src));
 editor_input(e,ED_REDO);editor_input(e,ED_PASTE);
 assert(!strcmp(editor_buffer(e)->data,src));
 editor_input(e,KEY_RIGHT);assert(editor_buffer(e)->cursor==5);
 editor_input(e,KEY_CTRL('a'));type(e,"One one ONE");
 editor_input(e,ED_FIND);type(e,"one");editor_input(e,ED_REPLACE);type(e,"two");
 editor_input(e,ED_ALL);assert(e->count==3&&!strcmp(editor_buffer(e)->data,"two two two"));
 editor_input(e,ED_UNDO);assert(!strcmp(editor_buffer(e)->data,"One one ONE"));
 editor_input(e,ED_CASE);editor_input(e,ED_ALL);assert(e->count==1);
 editor_input(e,ED_CANCEL);
 editor_io(e,&fs,1,0);assert(e->status==ED_SAVED);
 type(e,"!");editor_io(e,&fs,2,0);assert(e->status==ED_CONFIRM);
 editor_io(e,&fs,2,0);assert(!strcmp(editor_buffer(e)->data,"One two ONE"));
 assert(!ramfs_write(&fs,"a.cpp","external",8));
 editor_io(e,&fs,1,0);assert(e->status==ED_CONFLICT);
 editor_input(e,ED_AS);editor_input(e,KEY_DELETE);type(e,"copy.rs");
 assert(editor_input(e,13)==20);editor_io(e,&fs,20,0);
 assert(e->status==ED_SAVED&&e->tabs[0].language==5);
 assert(!ramfs_write(&fs,"bad.bin","\x80",1));editor_io(e,&fs,22,"bad.bin");
 assert(e->status==ED_NOT_TEXT&&!strcmp(editor_buffer(e)->data,"One two ONE"));
 editor_input(e,ED_TAB+1);assert(editor_buffer(e)->len==0);
 static char many[RAMFS_BYTES];memset(many,'x',sizeof many);
 assert(!ramfs_write(&fs,"full",many,sizeof many));editor_io(e,&fs,22,"full");
 strcpy(e->find,"x");strcpy(e->replace,"xx");editor_input(e,ED_ALL);
 assert(e->status==ED_FULL&&!memcmp(editor_buffer(e)->data,many,sizeof many));
 editor_input(e,ED_TAB);assert(!strcmp(editor_buffer(e)->data,"One two ONE"));
}
static void studio(void){
 wm_init(&w);live_init(&d);wm_open(&w,TOOL_PAINT);
 struct art *a=&w.art;ramfs_init(&fs);
 assert(!a->enabled);
 wm_key(&w,&d,'t');assert(a->enabled);
 wm_key(&w,&d,'S');assert(w.action==ART_WRITE);
 wm_key(&w,&d,'T');assert(!a->enabled);
 wm_key(&w,&d,'t');assert(a->enabled);
 wm_key(&w,&d,'t');assert(!a->enabled);
 art_input(a,ART_LINE);art_begin(a,1,1);art_move(a,5,1);art_move(a,1,6);art_end(a);
 assert(!art_color(art_view(a),ART_WIDTH+5)&&art_color(art_view(a),6*ART_WIDTH+1)==1);
 art_input(a,ART_UNDO);assert(!art_color(art_view(a),ART_WIDTH+1));
 art_input(a,ART_REDO);assert(art_color(art_view(a),ART_WIDTH+1)==1);
 art_input(a,ART_LAYER+1);art_input(a,ART_COLOR+6);art_input(a,ART_BUCKET);
 art_begin(a,0,0);assert(art_color(art_view(a),ART_SIZE-1)==6);
 art_input(a,ART_EYE);assert(art_color(art_view(a),ART_WIDTH+1)==1);
 art_input(a,ART_EYE);art_input(a,ART_CLEAR);art_input(a,ART_OVAL);art_input(a,ART_FILL);
 art_begin(a,14,14);art_move(a,2,2);art_end(a);
 assert(art_color(art_view(a),8*ART_WIDTH+8)==6);
 art_io(a,&fs,ART_WRITE,0);assert(a->status==ART_SAVED);
 art_input(a,ART_CLEAR);art_io(a,&fs,ART_READ,0);
 assert(a->status==ART_LOADED&&art_color(art_view(a),8*ART_WIDTH+8)==6);
 unsigned page=a->page;fs.entries[0].data[160]^=1;
 art_io(a,&fs,ART_READ,0);assert(a->status==ART_DAMAGED&&a->page==page);
 art_io(a,&fs,ART_BMP,0);assert(a->status==ART_EXPORTED);
 art_io(a,&fs,ART_IMPORT,0);assert(a->status==ART_IMPORTED);
 const struct artwork *p=art_view(a);assert(p->colors[art_color(p,8*ART_WIDTH+8)]==0xff695b);
 assert(p->colors[art_color(p,ART_WIDTH+1)]==0x151821);
 assert(!art_color(p,0));
}
static void calc(const char *s,int k){
 calc_input(&w.calc,&d,CALC_CLEAR);
 while(*s)calc_input(&w.calc,&d,*s++);
 calc_input(&w.calc,&d,k);
}
static void calculator(void){
 calc("2+3*(4-1.5)",'=');assert(!strcmp(d.answer,"9.5"));
 calc("1/0",'=');assert(w.calc.error==2);
 calc("999999999*999999999",'=');assert(!strcmp(d.answer,"999999998000000001"));
 calc_input(&w.calc,&d,'-');calc_input(&w.calc,&d,'1');calc_input(&w.calc,&d,'=');
 assert(!strcmp(d.answer,"999999998000000000"));
 calc("999999999*999999999/999999999",'=');assert(!strcmp(d.answer,"999999999"));
 calc("999999999*999999999/2",'=');assert(w.calc.error==3);
 calc("9223372036854775807+1",'=');assert(w.calc.error==3);
 calc("2^62",'=');assert(!strcmp(d.answer,"4611686018427387904"));
 calc("90000000000",CALC_MEMORY);int64_t saved=w.calc.memory;
 calc("90000000000",CALC_MEMORY);assert(w.calc.error==3&&saved==w.calc.memory);
 calc_input(&w.calc,&d,CALC_SCIENCE);
 calc("2^3^2",'=');assert(!strcmp(d.answer,"512"));
 calc("144",CALC_SQRT);assert(!strcmp(d.answer,"12"));
 calc("-1",CALC_SQRT);assert(w.calc.error==4);
 calc("90",CALC_SIN);assert(w.calc.last>=99999995&&w.calc.last<=100000005);
 calc_input(&w.calc,&d,CALC_PROGRAM);calc_input(&w.calc,&d,CALC_BITS64);
 calc_input(&w.calc,&d,CALC_BASE16);calc("FF<<8|3",'=');assert(w.calc.word==0xff03);
 calc_input(&w.calc,&d,CALC_BIT+63);assert(w.calc.word==0x800000000000ff03ull);
 calc_input(&w.calc,&d,CALC_BITS8);assert(w.calc.word==3);
 calc_input(&w.calc,&d,CALC_ENTRY+1);assert(w.calc.bits==64&&w.calc.base==16);
 calc_input(&w.calc,&d,'=');assert(w.calc.word==0x800000000000ff03ull);
}
static void clipboard(void){
 wm_init(&w);live_init(&d);wm_open(&w,1);
 type(&w.editor,"  1,25+2");wm_key(&w,&d,KEY_CTRL('a'));wm_key(&w,&d,KEY_CTRL('c'));
 wm_open(&w,2);wm_key(&w,&d,KEY_CTRL('v'));wm_key(&w,&d,13);
 assert(!strcmp(d.answer,"3.25"));
 wm_key(&w,&d,KEY_CTRL('c'));wm_open(&w,1);wm_key(&w,&d,KEY_RIGHT);
 wm_key(&w,&d,13);wm_key(&w,&d,KEY_CTRL('v'));
 assert(!strcmp(d.note,"  1,25+2\n  3.25"));
 wm_open(&w,2);wm_key(&w,&d,'4');
 assert(!calc_paste(&w.calc,&d,"1=2",3)&&!strcmp(d.expr,"4"));
}
static void keyboard(void){
 struct keyboard k={0};keyboard_decode(&k,0x1d);
 assert(keyboard_decode(&k,0x1f)==KEY_CTRL('s'));keyboard_decode(&k,0x9d);
 keyboard_decode(&k,0x2a);keyboard_decode(&k,0xe0);
 assert(keyboard_decode(&k,0x4b)==(KEY_EXTEND|KEY_LEFT));
 struct hid_keyboard hid={0};struct hid_keys keys;
 uint8_t report[8]={1,0,22};assert(hid_keyboard_report(&hid,report,8,&keys));
 assert(keys.count==1&&keys.keys[0]==KEY_CTRL('s'));
 report[0]=2;report[2]=79;assert(hid_keyboard_report(&hid,report,8,&keys));
 assert(keys.count==1&&keys.keys[0]==(KEY_EXTEND|KEY_RIGHT));
}
static void apps(void){
 wm_init(&w);live_init(&d);wm_display(&w,640,360);
 wm_open(&w,4);wm_mouse(&w,&d,640,360,0,0,0);
 struct wm_rect r=w.windows[4].rect;
 click(r.x+263,r.y+33,1);assert(w.apps);
 click(r.x+100,r.y+99,1);assert(w.app_row==1);
 click(r.x+r.w-60,r.y+r.h-38,1);assert(!w.app_confirm&&w.app_note&&!w.action);
 d.admin=1;wm_key(&w,&d,'i');assert(w.app_confirm==CA_ADD+1&&!w.action);
 wm_key(&w,&d,27);assert(!w.app_confirm&&w.apps);
 wm_key(&w,&d,'i');click(r.x+r.w-43,r.y+r.h-38,1);assert(w.action==APP_ACTION+CA_ADD);
 w.action=0;w.app_version[1]="1.0.0";wm_key(&w,&d,'g');
 assert(w.app_confirm==CA_GRANT+1);wm_key(&w,&d,'j');assert(!w.action&&!w.app_confirm);
 wm_key(&w,&d,'k');wm_key(&w,&d,'r');assert(w.action==APP_ACTION+CA_RUN);
 wm_key(&w,&d,27);assert(!w.apps);
}
int main(void){
 apps();
 panel();jobs();file_operations();editor();studio();calculator();keyboard();clipboard();
 puts("PASS desktop controls, editor, calculator, studio and keyboard bindings");
}
