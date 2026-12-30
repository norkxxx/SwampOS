#pragma once
void net_apps_poll(void);
int net_apps_command(const char *);

#include "net_summary.h"
enum peer_result net_apps_edit(const struct peer_editor *,unsigned action,int admin);
void net_apps_snapshot(struct net_summary *);
int net_apps_policy(unsigned action,int admin);
