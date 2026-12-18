#pragma once
#include "app_socket.h"
int net_device_begin(const struct app_socket *);
int net_device_poll(struct app_socket *);
void net_device_cancel(void);
int netlab_command(const char *);
