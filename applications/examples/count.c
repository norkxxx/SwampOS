/* A freestanding Linux utility. Same executable on Linux and SwampOS. */
typedef unsigned long word;
static long syscall3(word op,word fd,void *buffer,word size){
 __asm__ volatile("syscall":"+a"(op):"D"(fd),"S"(buffer),"d"(size):"rcx","r11","memory");
 return (long)op;
}
static char *emit(char *end,word n){
 do{*--end=(char)('0'+n%10);n/=10;}while(n);
 return end;
}
__attribute__((noreturn)) void _start(void){
 unsigned char block[512];
 word lines=0,words=0,bytes=0;int in_word=0;
 long read;
 while((read=syscall3(0,0,block,sizeof block))>0){
  for(long i=0;i<read;i++){
   unsigned char c=block[i];
   lines+=c=='\n';int part=c!=' '&&(c<9||c>13);
   words+=part&&!in_word;in_word=part;
  }
  bytes+=(word)read;
 }
 char b[80],*end=b+sizeof b,*p=end;
 *--p='\n';p=emit(p,bytes);*--p=' ';p=emit(p,words);*--p=' ';p=emit(p,lines);
 *--p=' ';*--p='t';*--p='n';*--p='u';*--p='o';*--p='C';
 int status=read<0?1:syscall3(1,1,p,(word)(end-p))!=end-p?13:0;
 syscall3(60,status,0,0);__builtin_unreachable();
}
