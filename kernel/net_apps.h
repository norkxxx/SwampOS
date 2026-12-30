#pragma once
void net_apps_poll(void);
int net_apps_command(const char *);

struct net_summary;
void net_apps_snapshot(struct net_summary *);
int net_apps_policy(unsigned action,int admin);
