#pragma once
#include "../../filesystem/ramfs/ramfs.h"
#define ART_WIDTH 96
#define ART_HEIGHT 48
#define ART_SIZE (ART_WIDTH*ART_HEIGHT)
#define ART_LAYERS 3
#define ART_HISTORY 9
#define ART_PROJECT "studio.swpaint"
#define ART_EXPORT "studio.bmp"
enum art_command {
 ART_STUDIO=700, ART_PENCIL, ART_ERASE, ART_PICKER, ART_BUCKET, ART_LINE, ART_BOX,
 ART_OVAL, ART_FILL, ART_SIZE_UP, ART_CLEAR, ART_FLIP_X, ART_FLIP_Y,
 ART_UNDO, ART_REDO, ART_EYE, ART_LAYER, ART_MERGE=ART_LAYER+ART_LAYERS,
 ART_GRID, ART_WRITE, ART_READ, ART_BMP, ART_IMPORT, ART_COLOR,
 ART_RED=ART_COLOR+16, ART_GREEN, ART_BLUE, ART_LAST
};
enum art_result {ART_OK,ART_SAVED,ART_LOADED,ART_FAILED,ART_HIDDEN,ART_EXPORTED,ART_IMPORTED,ART_AT_BOTTOM,ART_DAMAGED};
struct artwork {
 uint8_t pixels[ART_LAYERS][ART_SIZE];
 uint32_t colors[16];
 unsigned visible;
};
struct art {
 struct artwork pages[ART_HISTORY];
 unsigned page,undo,redo,enabled,tool,layer,ink,filled,radius,grid,dragging,status;
 int sx,sy,x,y;
 uint16_t queue[ART_SIZE];
 uint8_t file[RAMFS_BYTES];
};
static inline const struct artwork *art_view(const struct art *a){return a->pages+a->page;}
unsigned art_color(const struct artwork *,unsigned);
void art_init(struct art *);
unsigned art_input(struct art *,int);
void art_begin(struct art *,int,int);
void art_move(struct art *,int,int);
void art_end(struct art *);
void art_io(struct art *,struct ramfs *,unsigned,const char *);
