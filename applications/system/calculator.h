#pragma once
#include <stdint.h>
struct live_state;
enum calc_op {
 CALC_NORMAL=1000,CALC_SCIENCE,CALC_PROGRAM,CALC_CLEAR,CALC_MEMORY,CALC_RECALL,CALC_FORGET,
 CALC_SIN,CALC_COS,CALC_TAN,CALC_LN,CALC_LOG,CALC_SQRT,CALC_EXP,CALC_SQUARE,CALC_INV,
 CALC_PI,CALC_E,CALC_ANGLE,CALC_BASE2,CALC_BASE8,CALC_BASE10,CALC_BASE16,
 CALC_BITS8,CALC_BITS16,CALC_BITS32,CALC_BITS64,CALC_NOT,CALC_ROL,CALC_ROR,CALC_ANSWER,
 CALC_SIGN,CALC_PERCENT,CALC_HISTORY,CALC_ENTRY=1100,CALC_BIT=1200
};
struct calc_model {
 unsigned mode,rad,base,bits,error,history,count,after,memory_valid,whole;
 int64_t last,memory;
 uint64_t word;
 char recent[8][88];
 unsigned recent_mode[8],recent_base[8],recent_bits[8];
};
int calc_paste(struct calc_model *,struct live_state *,const char *,unsigned);
void calc_input(struct calc_model *,struct live_state *,int);
void calc_format_word(char *,uint64_t,unsigned);
