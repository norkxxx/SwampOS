#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int npp_valid_text(const char *,size_t);
unsigned npp_previous(const char *,unsigned);
unsigned npp_next(const char *,unsigned,unsigned);
int npp_same(const char *,const char *,unsigned,int);
int npp_keyword(int,const char *,unsigned);
typedef void (*raster_point)(int,int,void*);
void raster_line(int,int,int,int,void *,raster_point);
void raster_ellipse(int,int,int,int,void *,raster_point,int);
#ifdef __cplusplus
}
#endif
