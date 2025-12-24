#ifndef COND_H
#define COND_H

#include <stdint.h>


struct exp;
struct scope;
struct and;
struct or;
struct comp;

enum cond_rval_type {
	COND_RVALUE_EXP,
	COND_RVALUE_COMP,
        COND_RVALUE_AND,
	COND_RVALUE_OR
};

struct cond {
	enum cond_rval_type type;
	struct scope* scope;
	union {
		struct exp* exp;
		struct or* or;
		struct and* and;
		struct comp* comp;
	} rval;
};


struct cond* Cond(enum cond_rval_type t, void* value, struct scope* s);
void cond_free(struct cond* c);
void cond_add_tac(struct cond* c);

#endif /* COND_H */
