#pragma once
#include <stdint.h>
#define JOB_LIMIT 4u
enum job_request {JOB_PAUSE=12,JOB_RESUME,JOB_END};
struct job_info {
 uint64_t pid;
 const char *name;
 unsigned paused,steps,net;
};
/* Single Live seat. Only cooperative clients are controllable. Never expose
 * kernel tasks, pointers to VM state, command lines or socket data. */
int user_job_info(unsigned,struct job_info *);
int user_job_pause(uint64_t,unsigned);
const char *net_job_name(unsigned,uint64_t);
int net_job_end(unsigned,uint64_t);
unsigned jobs_snapshot(struct job_info *);
int jobs_control(uint64_t,unsigned);
int jobs_command(const char *);
