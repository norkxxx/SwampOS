#include "engines.h"
using UCHAR = unsigned char;
#include "../../third_party/notepad-plus-plus/PowerEditor/src/Utf8.h"
#include "../../third_party/notepad-plus-plus/scintilla/src/CharacterType.cxx"

static const char *const dictionaries[]={
#include "keywords.inc"
};
int npp_valid_text(const char *s,size_t n){
 for(size_t i=0;i<n;){
  unsigned c=static_cast<UCHAR>(s[i]);
  if((c<32&&c!='\n'&&c!='\t'&&c!='\r')||c==127||!Utf8::isValid(s+i,int(n-i)))return 0;
  if(c>=128){
   unsigned b=static_cast<UCHAR>(s[i+1]);
   if((c==0xe0&&b<0xa0)||(c==0xed&&b>=0xa0)||(c==0xf0&&b<0x90)||(c==0xf4&&b>=0x90))return 0;
  }
  i+=1+Utf8::continuationBytes(c);
 }
 return 1;
}
unsigned npp_previous(const char*s,unsigned p){return p?Utf8::characterStart(s,int(p)-1):0;}
unsigned npp_next(const char*s,unsigned p,unsigned n){
 if(p>=n)return n;
 unsigned next=p+1+Utf8::continuationBytes(static_cast<UCHAR>(s[p]));
 return next<n?next:n;
}
int npp_same(const char*a,const char*b,unsigned n,int sensitive){
 if(!sensitive)return !Scintilla::Internal::CompareNCaseInsensitive(a,b,n);
 for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;
 return 1;
}
int npp_keyword(int lang,const char *s,unsigned n){
 if(lang<=0||unsigned(lang)>sizeof dictionaries/sizeof *dictionaries||!n||n>32)return 0;
 const char *p=dictionaries[lang-1]+1;
 while(*p){
  const char *start=p;while(*p&&*p!=' ')++p;
  if(unsigned(p-start)==n&&npp_same(start,s,n,lang!=7))return 1;
  if(*p)p++;
 }
 return 0;
}
namespace doc {
using AlgoPixel=raster_point;
using AlgoHLine=void (*)(int,int,int,void*);
static int ABS(int x){return x<0?-x:x;}
#include "raster.inc"
}
void raster_line(int x,int y,int x1,int y1,void *ctx,raster_point point){
 doc::algo_line(x,y,x1,y1,ctx,point);
}
struct Span {void *ctx;raster_point plot;};
static void span(int x,int y,int end,void *pointer){
 auto s=static_cast<Span*>(pointer);
 for(;x<=end;x++)s->plot(x,y,s->ctx);
}
void raster_ellipse(int x,int y,int x1,int y1,void *ctx,raster_point point,int filled){
 if(x==x1||y==y1){doc::algo_line(x,y,x1,y1,ctx,point);return;}
 if(filled){Span s{ctx,point};doc::algo_ellipsefill(x,y,x1,y1,&s,span);}
 else doc::algo_ellipse(x,y,x1,y1,ctx,point);
}
