#pragma once
int storage_init(void);
int storage_command(const char *);
int storage_selftest(void);

#include <stddef.h>
#include <stdint.h>
/* Trusted desktop/shell interface; no userspace syscall. */
int storage_guard_read(const char *,uint64_t *,uint64_t *);
int storage_guard_apply(const char *,uint64_t,uint64_t);
const uint8_t *storage_package_source(const char *,size_t *);
void storage_live_preview(unsigned,char*,size_t);
int storage_gui_demo(unsigned char*,size_t);

int storage_gui_start(unsigned slot);
int storage_gui_poll(unsigned slot,unsigned char*,size_t,int*);

#include "../include/socket_abi.h"
struct user_image;
struct net_permit {
    uint64_t token;
    uint32_t inode;
    struct net_target peer;
};
int storage_net_dns(int mode);
uint64_t storage_net_revision(void);
int storage_net_info(const char *path,struct net_target *out);
/* Query with -1 or set an enum vpn_mode. Route changes invalidate old grants. */
int storage_net_route(const char *,int);
int storage_net_rule(const char *,const struct net_target *);
int storage_net_image(const char *,struct net_permit *,struct user_image *);
int storage_net_valid(const struct net_permit *);
