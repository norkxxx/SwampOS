#include "../kernel/depot.h"
#include <string.h>
static struct depot s;
static struct swp_meta meta;
void reset(const unsigned char *key){depot_init(&s,key);}
int verify(const unsigned char *data,unsigned n){return swp_verify(&meta,data,n,s.trust);}
int push(const unsigned char *data,unsigned n){return depot_put(&s,data,n,0);}
void begin(void){depot_begin(&s);}
int commit(int dry){return depot_commit(&s,dry);}
int undo(void){return depot_rollback(&s);}
int erase(const char *name){return depot_delete(&s,name);}
int grant(const char *name,int value){return depot_grant(&s,name,value);}
int granted(const char *name){const struct swp_entry *e=depot_lookup(&s,name);return e?(int)e->grant:-1;}
const char *installed(const char *name){
 const struct swp_entry *e=depot_lookup(&s,name);return e?e->meta.id.version:0;
}
int revision(void){return (int)s.revision;}
int match(const char *name,const char *path,const unsigned char *bytes,unsigned n){
 const struct swp_entry *e=depot_lookup(&s,name);
 size_t size;const unsigned char *body=depot_member(e,path,&size);
 return body&&n==size&&!memcmp(body,bytes,n)&&!depot_recheck(&s,e);
}
int damage(const char *name){
 struct swp_entry *e=(struct swp_entry *)depot_lookup(&s,name);
 if(!e)return -1;
 e->data[e->meta.member[0].offset]^=1;return depot_recheck(&s,e);
}
