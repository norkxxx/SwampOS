/* Only the supervisor's first 4 MiB remain mapped during a dispatch.
 * The guest's VA 0x400000 can therefore hold an ordinary static ELF image.
 * All host copies use the physical page list after restoring kernel CR3. */
#include "foreign.h"
#include "vm.h"
#include <string.h>
#define NX (1ull<<63)
#define MASK 0x000ffffffffff000ull
#ifdef FOREIGN_HOST
#include <stdlib.h>
static uint64_t allocate(void){return (uintptr_t)aligned_alloc(4096,4096);}
static void dispose(uint64_t p){free((void *)(uintptr_t)p);}
#else
static uint64_t allocate(void){return pmm_take(&frames);}
static void dispose(uint64_t p){pmm_release(&frames,p);}
#endif
static uint64_t *table(uint64_t pa){return (uint64_t *)(uintptr_t)(pa&MASK);}
static uint64_t take(struct foreign *g){
 if(g->used==F_ALLOC)return 0;
 uint64_t pa=allocate();
 if(!pa)return 0;
 memset(table(pa),0,4096);g->allocations[g->used++]=pa;
 return pa;
}
static uint64_t *child(struct foreign *g,uint64_t *t,unsigned i){
 if(!t)return 0;
 if(!t[i]){
  uint64_t a=take(g);if(!a)return 0;
  t[i]=a|7;
 }
 return (t[i]&7)==7?table(t[i]):0;
}
int foreign_init(struct foreign *g){
 memset(g,0,sizeof *g);
 g->root=take(g);if(!g->root)return 0;
 uint64_t *pd=child(g,child(g,table(g->root),0),0);
 if(!pd)return 0;
#ifndef FOREIGN_HOST
 uint64_t *original=table(table(table(vm_kernel_root())[0])[0]);
 pd[0]=original[0]&~4ull;pd[1]=original[1]&~4ull;
#endif
 return 1;
}
void foreign_destroy(struct foreign *g){
 while(g->used){
  uint64_t a=g->allocations[--g->used];
  volatile uint64_t *p=table(a);for(unsigned i=0;i<512;i++)p[i]=0;
  dispose(a);
 }
 memset(g,0,sizeof *g);
}
static int page(const struct foreign *g,uint64_t va){
 for(unsigned i=0;i<g->count;i++)if(g->page[i].va==(va&~4095ull))return (int)i;
 return -1;
}
unsigned foreign_rights(const struct foreign *g,uint64_t va){
 int i=page(g,va);return i<0?0:g->page[i].rights;
}
/* op 0 reads, 1 writes user data, 2 initializes the image before entry,
 * 3 probes the complete destination before an output side effect. */
int foreign_copy(struct foreign *g,uint64_t va,void *buf,size_t size,int op){
 if(va<F_LOW||va>=F_LIMIT||size>F_LIMIT-va)return 0;
 uint8_t *p=buf;
 while(size){
  int i=page(g,va);
  if(i<0||((op==1||op==3)&&!(g->page[i].rights&F_WRITE)))return 0;
  size_t offset=va&4095,n=4096-offset;if(n>size)n=size;
  uint8_t *b=(uint8_t *)(uintptr_t)g->page[i].pa+offset;
  if(op==0)memcpy(p,b,n);
  else if(op!=3)memcpy(b,p,n);
  if(op!=3)p+=n;
  va+=n;size-=n;
 }
 return 1;
}
int foreign_map(struct foreign *g,uint64_t va,uint64_t mem,unsigned flags,const void *data,size_t n){
 if(!mem||va<F_LOW||va>=F_LIMIT||mem>F_LIMIT-va||n>mem||(n&&!data)||
    (flags!=F_READ&&flags!=(F_READ|F_WRITE)&&flags!=(F_READ|F_EXEC)))return 0;
 for(uint64_t a=va&~4095ull;a<va+mem;a+=4096){
  if(g->count==F_MEMORY)return 0;
  uint64_t *pdpt=child(g,table(g->root),0);
  uint64_t *pd=child(g,pdpt,(a>>30)&511),*pt=child(g,pd,(a>>21)&511);
  unsigned index=(a>>12)&511;
  if(!pt||pt[index])return 0;
  uint64_t phys=take(g);if(!phys)return 0;
  pt[index]=phys|5|((flags&F_WRITE)?2:0)|((flags&F_EXEC)?0:NX);
  g->page[g->count++]=(typeof(g->page[0])){a,phys,flags};
 }
 return !n||foreign_copy(g,va,(void *)data,n,2);
}
