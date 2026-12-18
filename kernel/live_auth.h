#pragma once
#include <stdint.h>

/* Live media have one local seat, mirrored on COM1. Never use these
 * public demo credentials to unlock the installed system or any disk. */
enum auth_phase { AUTH_OFF, AUTH_NAME, AUTH_PASS, AUTH_USER, AUTH_SU, AUTH_ROOT };
enum auth_event { AUTH_NONE, AUTH_FIELD, AUTH_ASK, AUTH_DENY, AUTH_ENTER,
                  AUTH_ELEVATE, AUTH_CANCEL, AUTH_RESET, AUTH_WAIT };
struct login_view {
 char user[17];
 unsigned password, count, denied, delayed;
};
struct live_auth {
 enum auth_phase phase;
 struct login_view view;
 unsigned char secret[32];
 unsigned failures;
 uint64_t retry_at;
};
void auth_lock(struct live_auth *);
void auth_drop(struct live_auth *);
int auth_su(struct live_auth *);
int auth_tick(struct live_auth *,uint64_t);
enum auth_event auth_key(struct live_auth *,int,uint64_t);
int auth_admin_command(const char *);
static inline int auth_locked(const struct live_auth *a){
 return a->phase==AUTH_NAME||a->phase==AUTH_PASS;
}
enum elevation { ELEVATE_NONE, ELEVATE_SHELL, ELEVATE_ONCE, ELEVATE_INVALID };
enum elevation auth_parse(const char *,const char **);
