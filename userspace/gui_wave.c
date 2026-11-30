#include "swamp.h"

__attribute__((noreturn)) void _start(void){
 if(!(swamp_caps()&SWAMP_CAP_GUI))swamp_exit(13);
 unsigned char pixels[SWAMP_GUI_BYTES];
 for(unsigned phase=0;phase<48;phase++){
  for(unsigned y=0;y<SWAMP_GUI_HEIGHT;y++)for(unsigned x=0;x<SWAMP_GUI_WIDTH;x++){
   unsigned slope=(x+phase)%14;
   unsigned line=slope<=7?slope:14-slope;
   pixels[y*SWAMP_GUI_WIDTH+x]=y==line?5:1;
  }
  if(swamp_gui_publish(pixels)!=SWAMP_GUI_BYTES)swamp_exit(1);
  swamp_yield();
 }
 swamp_exit(0);
}
