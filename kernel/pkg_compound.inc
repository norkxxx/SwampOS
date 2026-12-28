/* Flat Windows Installer storages. At the 64 KiB input bound every normal
 * sector fits a single FAT sector. Directory IDs are separate from sectors.
 * Never follow external cabinets, transforms or embedded executable streams. */
#define CFB_END 0xfffffffeu
#define CFB_FREE 0xffffffffu
#define CFB_SECTORS (PKG_LIMIT/512)
struct cfb {
 bytes raw,fat;
 unsigned sectors,unit,mini_bytes,used_bytes;
 uint8_t used[CFB_SECTORS],small[PKG_LIMIT/64];
 uint8_t directories[CFB_SECTORS],pool[CFB_SECTORS],map[CFB_SECTORS];
 unsigned ndir,npool,nmap;
};
static bytes cfb_at(const struct cfb *c,unsigned i){
 return c->raw+(size_t)(i+1)*c->unit;
}
static int cfb_chain(struct cfb *c,uint8_t *ids,unsigned *count,unsigned sector,unsigned expected){
 unsigned n=0;
 *count=0;
 if(!expected)return sector==CFB_END||sector==CFB_FREE||!sector;
 while(sector!=CFB_END){
  if(sector>=c->sectors||c->used[sector]||n==expected)return 0;
  ids[n++]=sector;c->used[sector]=1;
  sector=le32(c->fat+4*sector);
 }
 *count=n;return n&&(expected==CFB_FREE||n==expected);
}
static unsigned cfb_name(bytes h,char *name){
 static const char digits[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._";
 unsigned len=le16(h+64),used=0;
 if(len<4||len>64||(len&1)||le16(h+len-2))return 0;
 unsigned at=0;
 if(le16(h)==0x4840){name[used++]='#';at+=2;}
 for(;at+2<len;at+=2){
  unsigned ch=le16(h+at);
  if(!ch)return 0;
  if(ch>=0x3800&&ch<0x4800){
   ch-=0x3800;name[used++]=digits[ch&63];name[used++]=digits[ch>>6];
  }else if(ch>=0x4800&&ch<0x4840)name[used++]=digits[ch-0x4800];
  else name[used++]=ch>=32&&ch<127?(char)ch:'?';
 }
 name[used]=0;return used;
}
static int cfb_stream(struct cfb *c,bytes h,uint8_t *dest){
 uint64_t size=le64(h+120);
 if(size>PKG_LIMIT-c->used_bytes)return 0;
 unsigned sector=le32(h+116);
 if(!size)return sector==CFB_END||sector==CFB_FREE||!sector;
 int mini=size<4096;
 unsigned width=mini?64:c->unit;
 for(unsigned remaining=(unsigned)size;remaining;){
  bytes src;
  if(mini){
   if(sector>=c->mini_bytes/64||sector>=c->nmap*(c->unit/4)||c->small[sector])return 0;
   c->small[sector]=1;
   unsigned pos=sector*64;
   src=cfb_at(c,c->pool[pos/c->unit])+pos%c->unit;
   unsigned ref=sector*4;
   sector=le32(cfb_at(c,c->map[ref/c->unit])+ref%c->unit);
  }else{
   if(sector>=c->sectors||c->used[sector])return 0;
   c->used[sector]=1;src=cfb_at(c,sector);sector=le32(c->fat+sector*4);
  }
  unsigned take=remaining<width?remaining:width;
  for(unsigned i=0;i<take;i++)dest[c->used_bytes++]=src[i];
  remaining-=take;
 }
 return sector==CFB_END;
}
static int msi(struct package *v,struct package_data *d,size_t size,unsigned unit){
 bytes p=d->input;
 unsigned version=le16(p+26),fat=le32(p+76),dirs=le32(p+40);
 if(size%unit||size<unit*3||le16(p+32)!=6||le32(p+56)!=4096||le32(p+44)!=1||le32(p+72))return 0;
 if((unit==512&&(version!=3||dirs))||(unit==4096&&(version!=4||!dirs||dirs>size/unit)))return 0;
 struct cfb c={.raw=p,.sectors=size/unit-1,.unit=unit};
 if(fat>=c.sectors)return 0;
 c.fat=cfb_at(&c,fat);c.used[fat]=1;
 if(le32(c.fat+fat*4)!=0xfffffffdu)return 0;
 if(!cfb_chain(&c,c.directories,&c.ndir,le32(p+48),dirs?dirs:CFB_FREE))return 0;
 bytes root=cfb_at(&c,c.directories[0]);
 if(le64(root+120)>size||le32(p+64)>c.sectors)return 0;
 c.mini_bytes=le32(root+120);
 if(!cfb_chain(&c,c.pool,&c.npool,le32(root+116),(c.mini_bytes+unit-1)/unit)||
    !cfb_chain(&c,c.map,&c.nmap,le32(p+60),le32(p+64)))return 0;
 unsigned todo[PKG_MAX],n=1,flags=0;
 uint8_t visited[PKG_LIMIT/128]={0};
 todo[0]=le32(root+76);
 while(n){
  unsigned i=todo[--n];
  if(!i||i>=c.ndir*(unit/128)||visited[i])return 0;
  visited[i]=1;
  bytes h=cfb_at(&c,c.directories[i/(unit/128)])+(i*128)%unit;
  if(h[66]!=2||le32(h+76)!=CFB_FREE)return 0;
  for(int j=68;j<=72;j+=4){
   unsigned id=le32(h+j);if(id==CFB_FREE)continue;
   if(n==PKG_MAX)return 0;
   todo[n++]=id;
  }
  char name[68];unsigned len=cfb_name(h,name),start=c.used_bytes;
  if(!len||!cfb_stream(&c,h,d->decoded))return 0;
  if(len==12&&MAGIC((bytes)name,"#_StringPool"))flags|=1;
  if(len==12&&MAGIC((bytes)name,"#_StringData"))flags|=2;
  if(len==8&&MAGIC((bytes)name,"#_Tables"))flags|=4;
  if(!item(v,(bytes)name,len,start,c.used_bytes-start))return 0;
  v->items[v->count-1].method=1;
 }
 if(flags!=7)return 0;
 v->format="MSI";v->info="Installer database streams  /  data only";
 return 1;
}
#undef CFB_SECTORS
#undef CFB_END
#undef CFB_FREE
