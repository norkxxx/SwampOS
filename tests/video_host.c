#include "live_menu.h"
#include <assert.h>
#include <stdio.h>

static struct gop_info modes[]={
 {0,1024,768,1,{0},1024},{0,1280,720,3,{0},1280},
 {0,1280,720,1,{0},1280},{0,1920,1080,0,{0},1920},
 {0,1600,900,1,{0},300},{0,640,480,1,{0},640}};
static unsigned free_count,sets,refuse,short_fb;
static struct gop_mode current={6,0,modes,sizeof *modes,0xe0000000,4*1024*768};
static status EFIAPI query(struct gop*g,uint32_t i,size_t*n,struct gop_info**info){
 assert(g->mode==&current&&i<6);
 *n=i==5?1:sizeof *modes;*info=&modes[i];return SUCCESS;
}
static status EFIAPI release(void *info){assert(info);free_count++;return SUCCESS;}
static status EFIAPI change(struct gop*g,uint32_t id){
 sets++;assert(id==0||id==2||id==3);
 if(id==2&&refuse)return UNSUPPORTED;
 g->mode->mode=id;g->mode->info=&modes[id];
 g->mode->fbsize=short_fb&&id==3?512:4*modes[id].height*modes[id].stride;
 return SUCCESS;
}
int main(void){
 boot b={.free_pool=release};struct gop g={.query=query,.set=change,.mode=&current};
 video_choose(&b,&g,VIDEO_AUTO);assert(current.mode==2&&sets==1&&free_count==6);
 video_choose(&b,&g,VIDEO_1080);assert(current.mode==3&&sets==2&&free_count==12);
 video_choose(&b,&g,VIDEO_KEEP);assert(current.mode==3&&sets==2&&free_count==12);
 refuse=1;video_choose(&b,&g,VIDEO_900);assert(current.mode==3&&sets==3);
 refuse=0;video_choose(&b,&g,VIDEO_XGA);assert(current.mode==0);
 short_fb=1;video_choose(&b,&g,VIDEO_1080);assert(current.mode==2&&sets==6);
 assert(!video_valid(&modes[1],sizeof *modes)&&!video_valid(&modes[4],sizeof *modes));
 assert(!video_valid(&modes[0],1)&&!video_valid(NULL,0));
 current.max=513;video_choose(&b,&g,VIDEO_XGA);assert(sets==6);
 puts("PASS: GOP auto, explicit, firmware default, BLT-only, bad stride, truncated framebuffer and fallback");
}
