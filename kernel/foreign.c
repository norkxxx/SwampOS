/* Host services for user-mode instructions. All calls run under kernel CR3.
 * File descriptors and process IDs are private to the single guest process. */
#include "foreign.h"
#include "audit.h"
#include "core.h"
#include <string.h>
extern void console_write(const char *,size_t);
static int output(struct foreign *g,uint64_t fd,uint64_t address,uint64_t length){
 if(fd!=1&&fd!=2)return -9;
 if(!g->console)return -13;
 if(!length)return 0;
 if(length>4096||length>8192-g->output)return -7;
 char buffer[4096];
 if(!foreign_copy(g,address,buffer,length,0))return -14;
 for(unsigned i=0;i<length;i++){
  unsigned char c=buffer[i];if((c<32||c>126)&&c!='\n'&&c!='\t')buffer[i]='.';
 }
 g->output+=(unsigned)length;console_write(buffer,length);return (int)length;
}
/* stdin is an optional immutable snapshot explicitly bound by the caller.
   No path, file descriptor or ambient mount is visible to an application. */
static int input(struct foreign *g,uint64_t fd,uint64_t address,uint64_t length){
 if(fd)return -9;
 if(!length||g->position==g->input_len)return 0;
 size_t n=g->input_len-g->position;
 if(n>4096)n=4096;
 if(n>length)n=length;
 if(!foreign_copy(g,address,0,n,3)||
    !foreign_copy(g,address,(void *)(g->input+g->position),n,1))return -14;
 g->position+=n;return (int)n;
}
static int vector_write(struct foreign *g,uint64_t fd,uint64_t vector,uint64_t count){
 if(count>16)return -22;
 int total=0;
 for(unsigned i=0;i<count;i++){
  uint64_t part[2];
  if(!foreign_copy(g,vector,part,sizeof part,0))return total?total:-14;
  int result=output(g,fd,part[0],part[1]);
  if(result<0)return total?total:result;
  total+=result;vector+=16;
 }
 return total;
}
static int unix_call(struct foreign *g,int *result){
 struct trap_frame *r=&g->frame;
 int darwin=g->abi==ABI_DARWIN;
 uint64_t call=r->rax;
 if((darwin&&call==0x2000001)||(!darwin&&(call==60||call==231))){
  *result=(int)(r->rdi&255);return 1;
 }
 int status=darwin?-78:-38;
 if(call==(darwin?0x2000003:0))status=input(g,r->rdi,r->rsi,r->rdx);
 else if(call==(darwin?0x2000004:1))status=output(g,r->rdi,r->rsi,r->rdx);
 else if(call==(darwin?0x2000079:20))status=vector_write(g,r->rdi,r->rsi,r->rdx);
 else if(call==(darwin?0x2000014:39))status=1;
 else if(!darwin&&(call==102||call==104||call==107||call==108))status=1000;
 else if(darwin&&(call==0x2000018||call==0x2000019))status=1000;
 if(darwin){
  r->rflags&=~1ull;
  if(status<0){status=-status;r->rflags|=1;}
 }
 r->rax=(uint64_t)(int64_t)status;return 0;
}
static int win_call(struct foreign *g,int *result){
 struct trap_frame *r=&g->frame;
 switch(r->rax){
 case WIN_RETURN:case WIN_EXIT:*result=(int)(r->rcx&255);return 1;
 case WIN_HANDLE:
  if((uint32_t)r->rcx==0xfffffff6u)r->rax=3;
  else if((uint32_t)r->rcx==0xfffffff5u)r->rax=1;
  else if((uint32_t)r->rcx==0xfffffff4u)r->rax=2;
  else {g->error=6;r->rax=UINT64_MAX;}
  return 0;
 case WIN_CMD:r->rax=F_ARGS;return 0;
 case WIN_PID:r->rax=1;return 0;
 case WIN_ERROR:r->rax=g->error;return 0;
 case WIN_WRITE:case WIN_CONSOLE:case WIN_READ:{
  uint64_t reserved;
  if(r->rsp>=F_LIMIT||!foreign_copy(g,r->rsp+40,&reserved,8,0)||reserved||
     (r->r9&&!foreign_copy(g,r->r9,0,4,3))){
   g->error=87;r->rax=0;return 0;
  }
  int n=r->rax==WIN_READ?(r->rcx==3?input(g,0,r->rdx,(uint32_t)r->r8):-9):output(g,r->rcx,r->rdx,(uint32_t)r->r8);
  uint32_t written=n<0?0:(uint32_t)n;
  if(r->r9)foreign_copy(g,r->r9,&written,4,1);
  r->rax=n>=0;g->error=n>=0?0:n==-13?5:n==-9?6:87;return 0;
 }
 default:*result=EXEC_PROFILE;return 1;
 }
}
int foreign_step(struct foreign *g,int *result){
 struct trap_frame *r=&g->frame;
 if(r->vector==32)return 0;
 if(r->vector<32){*result=0x100+(int)r->vector;return 1;}
 if(g->abi==ABI_PE&&r->vector==128)return win_call(g,result);
 if((g->abi==ABI_LINUX||g->abi==ABI_DARWIN)&&r->vector==129)return unix_call(g,result);
 *result=EXEC_PROFILE;return 1;
}
#ifndef FOREIGN_HOST
static struct foreign guest;
int foreign_run(const void *data,size_t n,unsigned argc,const char *const *argv,int console,const uint8_t *in,size_t bytes,enum abi *abi){
 *abi=ABI_NONE;int result=EXEC_BAD;
 if(bytes>8192||(bytes&&!in))return result;
 if(foreign_init(&guest)&&foreign_load(&guest,data,n,argc,argv)){
  *abi=guest.abi;guest.console=!!console;guest.input=in;guest.input_len=bytes;
  guest.started=ticks();result=EXEC_LIMIT;
  for(unsigned steps=0;steps<512&&!foreign_expired(&guest,ticks());steps++){
   struct trap_frame *r=&guest.frame;
   /* Never IRET to a noncanonical pointer supplied through SYSCALL. */
   if(r->rip<F_LOW||r->rip>=F_LIMIT||r->rsp<F_LOW||r->rsp>=F_LIMIT){
    result=0x10d;break;
   }
   r->cs=0x2b;r->ss=0x23;r->rflags=(r->rflags&0xcd5ull)|0x202;
   int status=foreign_enter(&guest);
   if(status){result=status;break;}
   if(foreign_step(&guest,&result))break;
  }
 }
 audit_add(&kernel_audit,29,result,((uint64_t)*abi<<32)|guest.output);
 foreign_destroy(&guest);
 return result;
}
#endif
