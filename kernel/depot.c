/* The Live seat has one synchronous writer. A transaction only publishes
   after checking the resulting dependency graph. The last committed index
   remains immutable until the next successful commit. */
#include "depot.h"
#include <string.h>
static int find(const struct swp_index *index,const char *name){
 for(unsigned i=0;i<STORE_SLOTS;i++)
  if(index->entries[i].length&&!strcmp(name,index->entries[i].meta.id.name))return (int)i;
 return -1;
}
void depot_init(struct depot *d,const uint8_t key[32]){
 memset(d,0,sizeof *d);d->prior=1;d->draft=2;memcpy(d->trust,key,32);
}
const struct swp_entry *depot_at(const struct depot *d,unsigned i){
 return i<STORE_SLOTS&&d->generations[d->current].entries[i].length?
  &d->generations[d->current].entries[i]:0;
}
const struct swp_entry *depot_lookup(const struct depot *d,const char *name){
 int i=find(&d->generations[d->current],name);
 return i<0?0:depot_at(d,(unsigned)i);
}
const uint8_t *depot_member(const struct swp_entry *e,const char *path,size_t *size){
 *size=0;
 if(!e||e->length>PKG_LIMIT||e->meta.files>STORE_FILES)return 0;
 for(unsigned i=0;i<e->meta.files;i++){
  const struct swp_member *file=&e->meta.member[i];
  if(!strcmp(file->path,path)&&file->offset<=e->length&&file->length<=e->length-file->offset){
   *size=file->length;return e->data+file->offset;
  }
 }
 return 0;
}
int depot_recheck(struct depot *d,const struct swp_entry *e){
 struct swp_meta check;
 if(!e)return SWP_NOT_FOUND;
 int code=swp_verify(&check,e->data,e->length,d->trust);
 if(code)return code;
 return memcmp(&check,&e->meta,sizeof check)?SWP_CORRUPT:SWP_OK;
}
void depot_abort(struct depot *d){
 memset(&d->generations[d->draft],0,sizeof(struct swp_index));
 d->changed=d->in_progress=0;
}
void depot_begin(struct depot *d){
 memcpy(&d->generations[d->draft],&d->generations[d->current],sizeof(struct swp_index));
 d->changed=0;d->in_progress=1;
}
static int reject(struct depot *d,int code){depot_abort(d);return code;}
int depot_put(struct depot *d,const uint8_t *bytes,size_t size,const struct swp_meta **out){
 if(out)*out=0;
 if(!d->in_progress)return SWP_ABORTED;
 struct swp_index *index=&d->generations[d->draft];
 struct swp_meta meta;
 int code=swp_verify(&meta,bytes,size,d->trust);
 if(code)return reject(d,code);
 int slot=find(index,meta.id.name);
 if(slot>=0){
  if(d->changed&(1u<<slot))return reject(d,SWP_DUPLICATE);
  int diff=swp_version_compare(meta.id.version,index->entries[slot].meta.id.version);
  if(diff<=0)return reject(d,diff?SWP_DOWNGRADE:SWP_SAME);
 }else{
  for(unsigned i=0;i<STORE_SLOTS;i++)if(!index->entries[i].length&&!(d->changed&(1u<<i))){slot=(int)i;break;}
  if(slot<0)return reject(d,SWP_NO_SPACE);
 }
 struct swp_entry *e=&index->entries[slot];
 memset(e,0,sizeof *e);
 memcpy(&e->meta,&meta,sizeof meta);memcpy(e->data,bytes,size);e->length=(unsigned)size;
 /* A new version always starts without runtime grants. */
 d->changed|=1u<<slot;
 if(out)*out=&e->meta;
 return SWP_OK;
}
int depot_delete(struct depot *d,const char *name){
 if(!d->in_progress)return SWP_ABORTED;
 struct swp_index *index=&d->generations[d->draft];
 int slot=find(index,name);
 if(slot<0)return reject(d,SWP_NOT_FOUND);
 if(d->changed&(1u<<slot))return reject(d,SWP_DUPLICATE);
 memset(&index->entries[slot],0,sizeof(struct swp_entry));
 d->changed|=1u<<slot;
 return SWP_OK;
}
static int validate(struct depot *d,struct swp_index *index){
 unsigned edges[STORE_SLOTS]={0},left=0;
 for(unsigned i=0;i<STORE_SLOTS;i++){
  struct swp_entry *e=&index->entries[i];
  if(e->length){
   if(depot_recheck(d,e))return SWP_CORRUPT;
   left|=1u<<i;
  }
 }
 for(unsigned i=0;i<STORE_SLOTS;i++)if(left&(1u<<i)){
  const struct swp_meta *m=&index->entries[i].meta;
  for(unsigned j=0;j<m->depends;j++){
   const struct swp_id *id=&m->dependencies[j];
   int target=find(index,id->name);
   if(target<0||strcmp(id->version,index->entries[target].meta.id.version))
    return (d->changed&(1u<<i))?SWP_DEPENDENCY:SWP_PROTECTED;
   edges[i]|=1u<<target;
  }
 }
 while(left){
  unsigned before=left;
  for(unsigned i=0;i<STORE_SLOTS;i++)if(!(edges[i]&left))left&=~(1u<<i);
  if(left==before)return SWP_CYCLE;
 }
 return SWP_OK;
}
int depot_commit(struct depot *d,int dry_run){
 if(!d->in_progress)return SWP_ABORTED;
 if(!d->changed)return reject(d,SWP_EMPTY);
 int code=validate(d,&d->generations[d->draft]);
 if(code||dry_run)return reject(d,code);
 unsigned free=d->prior;
 d->prior=d->current;d->current=d->draft;d->draft=free;
 d->revision++;d->has_prior=1;depot_abort(d);
 return SWP_OK;
}
int depot_grant(struct depot *d,const char *name,int console){
 if(d->in_progress)return SWP_ABORTED;
 struct swp_index *index=&d->generations[d->current];
 int slot=find(index,name);
 if(slot<0)return SWP_NOT_FOUND;
 struct swp_entry *e=&index->entries[slot];
 if(console){
  if(depot_recheck(d,e))return SWP_CORRUPT;
  if(!e->meta.console)return SWP_PERMISSION;
 }
 e->grant=!!console;return SWP_OK;
}
int depot_rollback(struct depot *d){
 if(d->in_progress||!d->has_prior)return SWP_NO_UNDO;
 int code=validate(d,&d->generations[d->prior]);
 if(code)return code;
 /* An earlier index must never restore a capability revoked since install. */
 for(unsigned i=0;i<STORE_SLOTS;i++)d->generations[d->prior].entries[i].grant=0;
 unsigned discard=d->current;
 d->current=d->prior;d->prior=discard;d->revision++;d->has_prior=0;
 memset(&d->generations[discard],0,sizeof(struct swp_index));
 return SWP_OK;
}
const char *depot_result(int code){
 static const char *const messages[]={
 "OK","Invalid or unsupported SWP container.","Invalid signed manifest.","Signature rejected.",
 "Payload hash mismatch.","Duplicate transaction member.","Store full.","Package not found.",
 "Version already installed.","Downgrade refused. Use rollback.","Unmet exact dependency.",
 "Dependency cycle.","Installed package needs this version.","No earlier generation.",
 "Manifest does not request console.","Empty transaction.","Stored package damaged.","Transaction aborted."
 };
 return (unsigned)code<sizeof messages/sizeof *messages?messages[code]:"Package error.";
}
