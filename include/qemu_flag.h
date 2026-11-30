#pragma once
#include <stdint.h>
static inline int qemu_hypervisor(void){uint32_t a=1,b,c,d;__asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d));if(!(c&(1u<<31)))return 0;a=0x40000000;__asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d));return (b==0x54474354&&c==0x43544743&&d==0x47435447)||(b==0x4b4d564b&&c==0x564b4d56&&d==0x0000004d);}
static uint8_t cfg_byte(void){uint8_t b;__asm__ volatile("inb %1,%0":"=a"(b):"Nd"((uint16_t)0x511));return b;}
static void cfg_select(uint16_t id){__asm__ volatile("outw %0,%1"::"a"(id),"Nd"((uint16_t)0x510));}
static inline int qemu_file_flag(const char *name){
 cfg_select(0);
 const char *sig="QEMU";
 for(unsigned j=0;j<4;j++)if(cfg_byte()!=(uint8_t)sig[j])return 0;
 cfg_select(0x19);
 uint32_t count=0;
 for(unsigned j=0;j<4;j++)count=(count<<8)|cfg_byte();
 if(count>512)return 0;
 unsigned length=0;while(length<56 && name[length])length++;
 if(length==56)return 0;
 for(unsigned i=0;i<count;i++){
  uint8_t e[64];for(unsigned j=0;j<64;j++)e[j]=cfg_byte();
  unsigned j=0;while(j<=length&&e[8+j]==(uint8_t)name[j])j++;
  if(j!=length+1)continue;
  if(e[0]||e[1]||e[2]||e[3]!=1)return 0;
  cfg_select((uint16_t)e[4]<<8|e[5]);return cfg_byte()=='1';
 }
 return 0;
}
