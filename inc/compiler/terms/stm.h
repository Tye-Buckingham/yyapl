#ifndef STM_H
#define STM_H

#include <stdint.h>

enum stm_rval_type {
	STM_RVALUE_ASSIGN,
	STM_RVALUE_DECLARE_ASSIGN,
	STM_RVALUE_FUNC,
	STM_RVALUE_CALL,
	STM_RVALUE_AWAIT,
	STM_RVALUE_COND,
	STM_RVALUE_LOOP,
	STM_RVALUE_RET,
	STM_RVALUE_RECORD,
	STM_ERROR_RECOVERY
};

struct assign;
struct declare;
struct func;
struct call;
struct cond;
struct loop;
struct ret;
struct record;

struct stm {
	enum stm_rval_type type;
	union {
		struct assign* assign;
		struct declare* declare;
		struct func* func;
		struct call* call;
		struct cond* cond;
		struct loop* loop;
		struct ret* ret;
		struct record* record;
	} rval;
};


struct stm* Stm(enum stm_rval_type t, void* value);
void stm_free(struct stm* s);

#endif /* STM_H */
