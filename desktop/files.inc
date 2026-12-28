static const char *file_notice(const struct file_browser *b){
 static const char *const labels[]={
  "Enter    Open        Right click    More actions        RAM clears on reboot",
  "Done","Source changed. Cancel and select it again.","Use letters, digits, dot, dash, slash or underscore.",
  "RAM storage full","That name is already in use.","Create the parent folder first.",
  "Moved to Trash. Restore it before reboot.","File restored.","Trash full. Restore or erase an item first.","Trash is empty."
 };
 return labels[b->status];
}
static void file_dialog(struct panel *v,const struct file_browser *b){
 const char *title[]={"New text file","New folder","Rename","Duplicate","Move to Trash","Restore"};
 int width=v->r.w;
 tool(v,9,58,"Cancel",FILE_CANCEL,0);
 label(v,79,31,width-105,title[b->edit-FILE_NEW],v->accent);
 if(b->edit==FILE_RESTORE){
  int step=(width-16)/4;
  for(unsigned i=0;i<b->count;i++)
   button(v,9+step*i,51,step-3,20,b->trash[i].path,FILE_PICK+i,i==b->slot?3:0);
  label(v,13,80,width-26,b->trash[b->slot].path,v->ink);
 }else if(b->edit>=FILE_RENAME){
  label(v,13,59,width-26,b->original.path,v->ink);
  value(v,13,79,45,b->original.n,v->accent);label(v,60,79,40,"bytes",v->muted);
 }else{
  label(v,13,59,width-26,"Use a RAM name or a path inside an existing folder.",v->ink);
  label(v,13,79,width-26,"Example     work/readme.txt",v->muted);
 }
 if(b->edit!=FILE_TRASH){
  tile(v,10,99,width-20,24,v->accent,32);
  int max=(width-43)/6;const char *name=b->draft+(b->length>(unsigned)max?b->length-max:0);
  label(v,18,106,width-36,b->length?name:"Type a name",b->length?v->ink:v->muted);
  label(v,13,130,width-26,b->confirm?"Erase permanently from Trash. Click again to confirm.":"Delete clears the name. Esc cancels.",b->confirm?0xff9f85:v->muted);
 }else label(v,13,106,width-26,"This file can be restored from Trash until reboot.",v->muted);
 button(v,12,151,108,23,b->edit==FILE_TRASH?"Move to Trash":b->edit==FILE_RESTORE?"Restore":"Apply",FILE_APPLY,b->edit==FILE_TRASH?2:1);
 if(b->edit==FILE_RESTORE)button(v,width-118,151,106,23,b->confirm?"Confirm erase":"Erase",FILE_ERASE,2);
 footer(v,b->status?file_notice(b):"Files in Live RAM are temporary.");
}
static void directory_panel(struct panel *v,const struct tools_state *t){
 int w=v->r.w,h=v->r.h;
 tool(v,9,47,"Back",DIR_BACK,0);
 tool(v,60,67,"All files",DIR_ALL,1);
 tool(v,131,75,"New folder",FILE_FOLDER,0);
 tool(v,w-120,49,"Prev",'k',0);tool(v,w-67,53,"Next",'j',0);
 label(v,14,54,w-28,"Choose a folder to show its files and descendants.",v->muted);
 unsigned rows=(h-92)/21,first=t->directory>=rows?t->directory-rows+1:0;
 if(!t->dir_count)label(v,14,86,w-28,"No folders yet.",v->ink);
 for(unsigned i=first;i<t->dir_count&&i<first+rows;i++){
  int y=69+21*(i-first);
  tile(v,9,y,w-18,20,t->directory==i?v->accent:v->muted,t->directory==i?54:15);
  if(v->p)ui_symbol(v->p,v->r.x+15,v->r.y+y+4,12,4,v->accent);
  label(v,35,y+5,w-55,t->directories[i],v->ink);
  if(hit((struct wm_rect){9,y,w-18,20},v->x,v->y))v->command=DIR_OPEN+i;
 }
 footer(v,"Enter    Show folder       Esc    Back       All files    Clear filter");
}
