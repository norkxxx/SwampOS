#pragma once
#include "user.h"

/* Static x86-64 console ABI profiles. No instruction interpreter or host OS. */
enum abi { ABI_NONE, ABI_LINUX, ABI_PE, ABI_DARWIN };
enum { F_READ=1,F_WRITE=2,F_EXEC=4 };
enum { WIN_RETURN,WIN_EXIT,WIN_HANDLE,WIN_WRITE,WIN_CONSOLE,WIN_CMD,WIN_ERROR,WIN_PID,WIN_READ,WIN_COUNT };
#define F_LOW 0x400000ull
#define F_LIMIT 0x400000000ull
#define F_GATE (F_LIMIT-0x20000)
#define F_ARGS (F_GATE+0x1000)
#define F_STACK (F_LIMIT-0x10000)
#define F_MEMORY 128
#define F_ALLOC 176
#define F_ARGUMENTS 12
struct foreign {
 uint64_t root,allocations[F_ALLOC],started;
 struct {uint64_t va,pa; unsigned rights;} page[F_MEMORY];
 unsigned used,count;
 enum abi abi;
 struct trap_frame frame;
 uint32_t error;
 unsigned console,output;
 const uint8_t *input;
 size_t input_len,position;
};
/* One synchronous dispatch budget, shared across calls and timer IRQs.
 * Unsigned subtraction also handles a tick counter crossing zero. */
static inline int foreign_expired(const struct foreign *g,uint64_t now){
 return now-g->started>=100;
}
enum { EXEC_BAD=-1,EXEC_BUSY=-2,EXEC_PROFILE=-3,EXEC_LIMIT=-4,EXEC_CPU=-5 };
int foreign_init(struct foreign *);
void foreign_destroy(struct foreign *);
int foreign_map(struct foreign *,uint64_t,uint64_t,unsigned,const void *,size_t);
int foreign_copy(struct foreign *,uint64_t,void *,size_t,int);
unsigned foreign_rights(const struct foreign *,uint64_t);
int foreign_load(struct foreign *,const uint8_t *,size_t,unsigned,const char *const *);
int foreign_step(struct foreign *,int *);
int foreign_run(const void *,size_t,unsigned,const char *const *,int,const uint8_t *,size_t,enum abi *);
int foreign_enter(struct foreign *);
