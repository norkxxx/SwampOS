#pragma once
/* Freestanding string operations provided by kernel/freestanding.c. */
#include <stddef.h>
void *memcpy(void *restrict dst,const void *restrict src,size_t size);
void *memset(void *dst,int value,size_t size);
int memcmp(const void *a,const void *b,size_t size);
size_t strlen(const char *s);
int strcmp(const char *a,const char *b);
