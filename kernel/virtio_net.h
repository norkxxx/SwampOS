#pragma once
#include "app_socket.h"
#include "net_summary.h"
struct net_summary net_snapshot(void);
int net_toggle(int enable);
int net_device_begin(struct app_socket *);
void net_device_poll(void);
void net_device_cancel(struct app_socket *);
void net_device_status(void);
int netlab_command(const char *);
