#pragma once
#include "efi.h"
struct gop_info {uint32_t version,width,height,format,masks[4],stride;};
struct gop_mode {uint32_t max,mode;struct gop_info *info;size_t size;uint64_t fb;size_t fbsize;};
struct gop {
 status (EFIAPI *query)(struct gop*,uint32_t,size_t*,struct gop_info**);
 status (EFIAPI *set)(struct gop*,uint32_t);
 void *blt;
 struct gop_mode *mode;
};
_Static_assert(offsetof(struct gop,mode)==24&&sizeof(struct gop_info)==36,"x64 GOP ABI");
enum { VIDEO_AUTO, VIDEO_720, VIDEO_900, VIDEO_1080, VIDEO_XGA, VIDEO_KEEP, VIDEO_COUNT };
static inline const ch16 *video_label(unsigned choice){
 static const ch16 *const names[]={S("Auto (prefer 1280x720)"),S("1280x720"),S("1600x900"),
                                    S("1920x1080"),S("1024x768"),S("Firmware default")};
 return names[choice<VIDEO_COUNT?choice:0];
}
static inline int video_valid(const struct gop_info *i,size_t n){
 return i&&n>=sizeof *i&&i->format<=1&&i->width>=640&&i->height>=360&&
  i->width<=4096&&i->height<=4096&&i->stride>=i->width&&i->stride<=8192&&
  (uint64_t)i->stride*i->height*4<=64ull*1024*1024;
}
static inline int video_current(const struct gop_mode *m){
 return m&&video_valid(m->info,m->size)&&m->fb>=128ull*1024*1024&&!(m->fb&4095)&&
        m->fb<(1ull<<52)&&m->fbsize>=(uint64_t)m->info->stride*m->info->height*4&&
        (1ull<<52)-m->fb>=(uint64_t)m->info->stride*m->info->height*4;
}
/* QueryMode returns an owned pool allocation. SetMode may replace both
 * Mode and Info, so never reuse those pointers after switching. */
static inline void video_choose(boot *bs,struct gop *g,unsigned choice){
 if(!bs||!bs->free_pool||!g||!g->query||!g->set||!g->mode||choice>=VIDEO_KEEP)return;
 static const uint16_t modes[][2]={{1280,720},{1600,900},{1920,1080},{1024,768},
                                   {1280,800},{1366,768},{1360,768},{1440,900},{1280,960},{1280,1024},{800,600}};
 enum { COUNT=sizeof modes/sizeof modes[0] };
 static const unsigned preference[COUNT]={0,4,5,6,1,7,2,8,9,3,10};
 uint32_t ids[COUNT];
 for(unsigned j=0;j<COUNT;j++)ids[j]=UINT32_MAX;
 unsigned saved=g->mode->mode,max=g->mode->max;
 if(!max||max>512)return;
 for(unsigned i=0;i<max;i++){
  struct gop_info *info=0;size_t n=0;
  if(g->query(g,i,&n,&info)!=SUCCESS)continue;
  if(video_valid(info,n))
   for(unsigned j=0;j<COUNT;j++)
    if(info->width==modes[j][0]&&info->height==modes[j][1]&&(ids[j]==UINT32_MAX||i==saved))ids[j]=i;
  if(info)bs->free_pool(info);
 }
 for(unsigned i=0;i<=COUNT;i++){
  if(!i&&!choice)continue;
  unsigned j=i?preference[i-1]:choice-1;
  if(ids[j]==UINT32_MAX||(i&&choice==j+1))continue;
  if(!g->mode)return;
  if(g->mode->mode!=ids[j]&&g->set(g,ids[j])!=SUCCESS)continue;
  if(video_current(g->mode)&&g->mode->info->width==modes[j][0]&&g->mode->info->height==modes[j][1])return;
 }
 if(g->mode&&saved<max&&g->mode->mode!=saved)g->set(g,saved);
}
