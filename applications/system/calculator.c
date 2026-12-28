#include "calculator.h"
#include "../../kernel/live.h"
#include <limits.h>

/* Eight decimal places, integer operations only. The kernel does not grant
 * ownership of FPU registers to the desktop. */
#define UNIT 100000000LL
#define PI 314159265LL
#define LN2 69314718LL
typedef int64_t fixed;
struct parser {const char *s;unsigned bad,depth,base,whole;uint64_t mask;};
static uint64_t magnitude(fixed n){return n<0?0-(uint64_t)n:(uint64_t)n;}
static fixed error(struct parser *p,unsigned code){if(!p->bad)p->bad=code;return 0;}
static fixed scale(struct parser *p,fixed a,fixed b,fixed divisor){
 if(!divisor)return error(p,2);
 uint64_t d=magnitude(divisor);
 __uint128_t prod=(__uint128_t)magnitude(a)*magnitude(b)+d/2;
 uint64_t hi=prod>>64,lo=(uint64_t)prod,q,r;
 if(hi>=d)return error(p,3);
 __asm__("divq %4":"=a"(q),"=d"(r):"a"(lo),"d"(hi),"rm"(d):"cc");
 if(q>INT64_MAX)return error(p,3);
 return ((a<0)^(b<0)^(divisor<0))?-(fixed)q:(fixed)q;
}
static fixed add(struct parser *p,fixed a,fixed b){
 fixed x;
 return __builtin_add_overflow(a,b,&x)||x==INT64_MIN?error(p,3):x;
}
static fixed mul(struct parser*p,fixed a,fixed b){return scale(p,a,b,UNIT);}
static fixed divide(struct parser*p,fixed a,fixed b){return scale(p,a,UNIT,b);}
static fixed root(struct parser*p,fixed n){
 if(n<0)return error(p,4);
 __uint128_t v=(__uint128_t)n*UNIT;
 uint64_t lo=0,hi=1ull<<45;
 while(lo+1<hi){
  uint64_t mid=(lo+hi)/2;
  if((__uint128_t)mid*mid<=v)lo=mid;else hi=mid;
 }
 return lo;
}
static fixed logarithm(struct parser*p,fixed x){
 if(x<=0)return error(p,4);
 int k=0;
 while(x>=2*UNIT){x/=2;k++;}
 while(x<UNIT){x*=2;k--;}
 fixed z=divide(p,x-UNIT,x+UNIT),z2=mul(p,z,z),sum=z;
 for(int i=3;i<31;i+=2){z=mul(p,z,z2);sum+=z/i;}
 return k*LN2+sum*2;
}
static fixed exponential(struct parser*p,fixed x){
 if(x>26*UNIT)return error(p,3);
 if(x< -20*UNIT)return 0;
 int k=(int)(x/LN2);x%=LN2;
 fixed sum=UNIT,t=UNIT;
 for(int i=1;i<=16;i++){t=scale(p,t,x,i*UNIT);sum+=t;}
 return k<0?sum/(1ll<<-k):scale(p,sum,1ll<<k,1);
}
static fixed power(struct parser*p,fixed x,fixed n){
 if(p->whole){
  if(n<0)return error(p,3);
  fixed y=1;
  for(;n&&!p->bad;n>>=1){
   if(n&1)y=scale(p,y,x,1);
   if(n>1)x=scale(p,x,x,1);
  }
  return y;
 }
 if(n%UNIT)return exponential(p,mul(p,logarithm(p,x),n));
 uint64_t e=magnitude(n)/UNIT;
 if(n<0)x=divide(p,UNIT,x);
 fixed result=UNIT;
 while(e&&!p->bad){
  if(e&1)result=mul(p,result,x);
  e>>=1;if(e)x=mul(p,x,x);
 }
 return result;
}
static fixed sine(struct parser*p,fixed x){
 x%=2*PI;
 if(x>PI)x-=2*PI;
 if(x< -PI)x+=2*PI;
 if(x>PI/2)x=PI-x;
 if(x< -PI/2)x=-PI-x;
 fixed t=x,sum=t,minus=-mul(p,x,x);
 for(int i=2;i<=16;i+=2){t=scale(p,t,minus,UNIT*i*(i+1));sum+=t;}
 return sum;
}
static int digit(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static int priority(char c,int binary){
 if(c=='+'||c=='-')return 5;
 if(c=='*'||c=='/'||c=='%')return 6;
 if(c=='^')return binary?2:7;
 if(binary){if(c=='|')return 1;if(c=='&')return 3;if(c=='<'||c=='>')return 4;}
 return 0;
}
static void spaces(struct parser *p){while(*p->s==' ')p->s++;}
static fixed decimal_expr(struct parser*p,int floor){
 if(++p->depth>18)return error(p,1);
 spaces(p);fixed a=0;
 if(*p->s=='('){
  p->s++;a=decimal_expr(p,1);spaces(p);
  if(*p->s!=')')return error(p,1);
  p->s++;
 }else if(*p->s=='-'||*p->s=='+'){
  int neg=*p->s++=='-';a=decimal_expr(p,7);if(neg)a=-a;
 }else{
  int digits=0;
  while(*p->s>='0'&&*p->s<='9'){
   a=add(p,scale(p,a,10,1),(*p->s++-'0')*(p->whole?1:UNIT));digits++;
  }
  if(*p->s=='.'){
   if(p->whole)return error(p,3);
   p->s++;fixed factor=UNIT/10;
   while(*p->s>='0'&&*p->s<='9'){
    if(!factor)return error(p,1);
    a=add(p,a,(*p->s++-'0')*factor);factor/=10;digits++;
   }
  }
  if(!digits)return error(p,1);
 }
 while(!p->bad){
  spaces(p);char op=*p->s;int rank=priority(op,0);if(rank<floor)break;
  p->s++;fixed b=decimal_expr(p,rank+(op!='^'));
  if(p->bad)break;
  switch(op){
  case '+':a=add(p,a,b);break;
  case '-':a=add(p,a,-b);break;
  case '*':a=scale(p,a,b,p->whole?1:UNIT);break;
  case '/':
   if(!b)return error(p,2);
   if(p->whole&&a%b)return error(p,3);
   a=p->whole?a/b:divide(p,a,b);break;
  case '^':a=power(p,a,b);break;
  case '%':a=b?a%b:error(p,2);break;
  }
 }
 p->depth--;return a;
}
static uint64_t binary_expr(struct parser*p,int floor){
 if(++p->depth>18)return error(p,1);
 spaces(p);uint64_t a=0;
 if(*p->s=='('){
  p->s++;a=binary_expr(p,1);spaces(p);
  if(*p->s!=')')return error(p,1);
  p->s++;
 }else if(*p->s=='~'||*p->s=='-'){
  char sign=*p->s++;a=binary_expr(p,7);a=sign=='~'?~a:0-a;
 }else{
  int d=0,n=0;
  while((d=digit(*p->s))>=0){
   if((unsigned)d>=p->base)return error(p,5);
   a=a*p->base+d;p->s++;n++;
  }
  if(!n)return error(p,1);
 }
 a&=p->mask;
 while(!p->bad){
  spaces(p);char op=*p->s;int rank=priority(op,1);if(rank<floor)break;
  p->s++;
  if((op=='<'||op=='>')&&*p->s==op)p->s++;
  uint64_t b=binary_expr(p,rank+1);
  if(p->bad)break;
  if(!b&&(op=='/'||op=='%'))return error(p,2);
  switch(op){
  case '+':a+=b;break;case '-':a-=b;break;case '*':a*=b;break;
  case '/':a/=b;break;case '%':a%=b;break;
  case '^':a^=b;break;case '|':a|=b;break;case '&':a&=b;break;
  case '<':a=b>=64?0:a<<b;break;case '>':a=b>=64?0:a>>b;break;
  }
  a&=p->mask;
 }
 p->depth--;return a;
}
static unsigned length(const char *s){unsigned i=0;while(s[i])i++;return i;}
static void copy(char *d,const char *s){while((*d++=*s++));}
void calc_format_word(char *s,uint64_t v,unsigned base){
 char buf[66];unsigned n=0;
 if(base<2||base>16)base=10;
 do{buf[n++]="0123456789ABCDEF"[v%base];v/=base;}while(v);
 while(n)*s++=buf[--n];
 *s=0;
}
static void decimal_text(char *s,fixed a){
 if(a<0)*s++='-';
 uint64_t v=magnitude(a);
 calc_format_word(s,v/UNIT,10);s+=length(s);
 if(v%UNIT){
  *s++='.';
  for(int place=UNIT/10;place;place/=10)*s++='0'+v/place%10;
  while(s[-1]=='0')s--;
  *s=0;
 }
}
static void integer_text(char *s,fixed a){
 if(a<0)*s++='-';
 calc_format_word(s,magnitude(a),10);
}
static void append(struct live_state*d,const char *text){
 unsigned n=length(text);
 if(d->expr_len+n>=sizeof d->expr)return;
 copy(d->expr+d->expr_len,text);d->expr_len+=n;
}
static void clear_entry(struct live_state*d){d->expr_len=0;d->expr[0]=0;}
static void remember(struct calc_model*c,struct live_state*d){
 for(unsigned i=c->count<8?c->count:7;i;i--){
  copy(c->recent[i],c->recent[i-1]);c->recent_mode[i]=c->recent_mode[i-1];c->recent_base[i]=c->recent_base[i-1];c->recent_bits[i]=c->recent_bits[i-1];
 }
 copy(c->recent[0],d->answer);c->recent_mode[0]=c->mode;c->recent_base[0]=c->base;c->recent_bits[0]=c->bits;
 if(c->count<8)c->count++;
}
int calc_paste(struct calc_model *c,struct live_state *d,const char *src,unsigned n){
 if(!n)return 0;
 if(n>=sizeof d->expr-d->expr_len){c->error=6;return 0;}
 char cleaned[sizeof d->expr];
 for(unsigned i=0;i<n;i++){
  char ch=src[i];
  if(ch==','&&c->mode!=2)ch='.';
  int value=digit(ch);
  int number=value>=0&&(unsigned)value<(c->mode==2?c->base:10);
  if(!number&&!priority(ch,c->mode==2)&&ch!='('&&ch!=')'&&ch!=' '&&
     ch!=(c->mode==2?'~':'.')){c->error=6;return 0;}
  cleaned[i]=ch;
 }
 cleaned[n]=0;append(d,cleaned);c->after=c->error=c->history=0;return 1;
}
void calc_input(struct calc_model*c,struct live_state*d,int k){
 if(!c->base){c->base=10;c->bits=32;}
 c->error=0;
 if(k==CALC_HISTORY){c->history^=1;return;}
 if(k>=CALC_ENTRY&&k<CALC_ENTRY+8){
  unsigned i=k-CALC_ENTRY;
  if(i<c->count){
   c->mode=c->recent_mode[i];c->base=c->recent_base[i];c->bits=c->recent_bits[i];d->answer[0]=0;
   clear_entry(d);append(d,c->recent[i]);c->after=c->history=0;
  }
  return;
 }
 c->history=0;
 if(k>=CALC_NORMAL&&k<=CALC_PROGRAM){
  unsigned mode=k-CALC_NORMAL;
  if((mode==2)!=(c->mode==2)){clear_entry(d);d->answer[0]=0;c->after=0;}
  c->mode=mode;return;
 }
 if(k==CALC_ANGLE){c->rad^=1;return;}
 if(k==CALC_FORGET){c->memory_valid=0;c->memory=0;return;}
 if(k==CALC_CLEAR){clear_entry(d);d->answer[0]=0;c->word=c->last=c->after=c->whole=0;return;}
 if(k==8||k==127){if(d->expr_len)d->expr[--d->expr_len]=0;c->after=0;return;}
 if(k==CALC_ANSWER||k==CALC_PI||k==CALC_E||k==CALC_RECALL){
  if(k==CALC_RECALL&&!c->memory_valid)return;
  char b[80];
  if(c->mode==2)calc_format_word(b,c->word,c->base);
  else if(k==CALC_ANSWER&&c->whole)integer_text(b,c->last);
  else decimal_text(b,k==CALC_PI?PI:k==CALC_E?271828183:k==CALC_RECALL?c->memory:c->last);
  if(d->expr_len+length(b)>=sizeof d->expr){c->error=7;return;}
  append(d,b);c->after=0;return;
 }
 if(k>=32&&k<=126&&k!='='){
  int op=priority((char)k,c->mode==2),dig=digit((char)k);
  if(!op&&k!='('&&k!=')'&&k!=' '){
   if(c->mode==2){
    if(k!='~'&&(dig<0||(unsigned)dig>=c->base)){c->error=5;return;}
   }else if(k!='.'&&(dig<0||dig>9))return;
  }
  if(c->after&&op&&k!='(')append(d,d->answer);
  if(d->expr_len+1>=sizeof d->expr){c->error=7;return;}
  char t[]={(char)k,0};append(d,t);c->after=0;return;
 }
 if(k!=10&&k!=13&&k!='='&&k<CALC_NORMAL)return;
 struct parser p={.s=d->expr,.mask=UINT64_MAX>>(64-c->bits),.base=c->base};
 if(c->mode==2){
  uint64_t w=d->expr_len?binary_expr(&p,1):c->word;
  if(p.bad||*p.s){c->error=p.bad?p.bad:1;return;}
  if(k>=CALC_BASE2&&k<=CALC_BASE16){const unsigned bases[]={2,8,10,16};c->base=bases[k-CALC_BASE2];}
  if(k>=CALC_BITS8&&k<=CALC_BITS64)c->bits=8u<<(k-CALC_BITS8);
  if(k==CALC_NOT)w=~w;
  if(k==CALC_ROL)w=(w<<1)|(w>>(c->bits-1));
  if(k==CALC_ROR)w=(w>>1)|(w<<(c->bits-1));
  if(k>=CALC_BIT&&k<CALC_BIT+(int)c->bits)w^=1ull<<(k-CALC_BIT);
  c->word=w&(UINT64_MAX>>(64-c->bits));
  calc_format_word(d->answer,c->word,c->base);
 }else{
  fixed a=d->expr_len?decimal_expr(&p,1):c->last;
  /* Retain exact wide integer products. Only accept this pass when every
   * operand and intermediate division is integral. Never truncate fractions. */
  if(d->expr_len&&p.bad==3){
   p=(struct parser){.s=d->expr,.whole=1};
   a=decimal_expr(&p,1);
  }else if(!d->expr_len)p.whole=c->whole;
  if(p.bad||*p.s){c->error=p.bad?p.bad:1;return;}
  if(p.whole&&magnitude(a)<=INT64_MAX/UNIT){a*=UNIT;p.whole=0;}
  if(p.whole){
   if(k==CALC_SIGN)a=-a;
   else if(k!='='&&k!=10&&k!=13){c->error=3;return;}
   integer_text(d->answer,a);c->whole=1;c->last=a;
   clear_entry(d);c->after=1;remember(c,d);return;
  }
  switch(k){
  case CALC_MEMORY:{
   fixed sum=add(&p,c->memory,a);
   if(!p.bad){c->memory=sum;c->memory_valid=1;}
   break;
  }
  case CALC_SIGN:a=-a;break;
  case CALC_PERCENT:a/=100;break;
  case CALC_SIN:case CALC_COS:case CALC_TAN:{
   fixed angle=c->rad?a%(2*PI):scale(&p,a%(360*UNIT),PI,180*UNIT);
   fixed s=sine(&p,angle),cos=sine(&p,angle+PI/2);
   if(magnitude(s)<3)s=0;
   if(magnitude(cos)<3)cos=0;
   a=k==CALC_SIN?s:k==CALC_COS?cos:divide(&p,s,cos);
   break;
  }
  case CALC_SQRT:a=root(&p,a);break;
  case CALC_LN:a=logarithm(&p,a);break;
  case CALC_LOG:a=divide(&p,logarithm(&p,a),230258509);break;
  case CALC_EXP:a=exponential(&p,a);break;
  case CALC_SQUARE:a=mul(&p,a,a);break;
  case CALC_INV:a=divide(&p,UNIT,a);break;
  }
  if(p.bad){c->error=p.bad;return;}
  c->whole=0;c->last=a;decimal_text(d->answer,a);
 }
 clear_entry(d);c->after=1;remember(c,d);
}
