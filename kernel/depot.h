#pragma once
#include "packages.h"

/* SwampPKG v1 Live profile. Each generation owns its bytes, including the
   signed manifest. There are no references into a mutable mount or RAMFS. */
#define STORE_SLOTS 8u
#define STORE_FILES (PKG_MAX-2u)
#define STORE_DEPENDS (STORE_SLOTS-1u)
#define STORE_VERSION 30u
#define STORE_NAME 64u
#define STORE_MANIFEST 8192u

struct swp_id {char name[STORE_NAME],version[STORE_VERSION];};
struct swp_member {char path[88];uint32_t offset,length;};
struct swp_meta {
 struct swp_id id,dependencies[STORE_DEPENDS];
 unsigned depends,files,console;
 struct swp_member member[STORE_FILES];
};
struct swp_entry {
 struct swp_meta meta;
 unsigned length,grant;
 uint8_t data[PKG_LIMIT];
};
struct swp_index {struct swp_entry entries[STORE_SLOTS];};
struct depot {
 struct swp_index generations[3];
 unsigned current,prior,draft,changed,has_prior,in_progress;
 uint64_t revision;
 uint8_t trust[32];
};
enum swp_result {
 SWP_OK,SWP_BAD_ZIP,SWP_BAD_MANIFEST,SWP_BAD_SIGNATURE,SWP_HASH,SWP_DUPLICATE,
 SWP_NO_SPACE,SWP_NOT_FOUND,SWP_SAME,SWP_DOWNGRADE,SWP_DEPENDENCY,SWP_CYCLE,
 SWP_PROTECTED,SWP_NO_UNDO,SWP_PERMISSION,SWP_EMPTY,SWP_CORRUPT,SWP_ABORTED
};
int swp_verify(struct swp_meta *,const uint8_t *,size_t,const uint8_t key[32]);
int swp_version_compare(const char *,const char *);
void depot_init(struct depot *,const uint8_t key[32]);
const struct swp_entry *depot_at(const struct depot *,unsigned);
const struct swp_entry *depot_lookup(const struct depot *,const char *);
const uint8_t *depot_member(const struct swp_entry *,const char *,size_t *);
int depot_recheck(struct depot *,const struct swp_entry *);
void depot_begin(struct depot *);
int depot_put(struct depot *,const uint8_t *,size_t,const struct swp_meta **);
int depot_delete(struct depot *,const char *);
int depot_commit(struct depot *,int dry_run);
void depot_abort(struct depot *);
int depot_grant(struct depot *,const char *,int);
int depot_rollback(struct depot *);
const char *depot_result(int);
int depot_command(const char *,int);

/* Shared by the desktop and the shell on the single Live seat. */
enum catalog_action { CA_VERIFY,CA_ADD,CA_UPDATE,CA_GRANT,CA_REVOKE,CA_REMOVE,CA_ROLLBACK,CA_RUN };
#define CATALOG_COUNT 5u
#define CA_NEED_ROOT 1001
#define CA_UNAVAILABLE 1002
#define CA_BAD_ITEM 1003
#define CA_RUN_FAILED 1004
const char *catalog_name(unsigned);
const struct swp_entry *catalog_installed(unsigned);
const char *catalog_message(int);
int catalog_action(unsigned,enum catalog_action,int,int *);
unsigned catalog_revision(void);
