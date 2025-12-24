#ifndef ASSIGN_H
#define ASSIGN_H

#include <stdint.h>

#include "id_list.h"
#include "exp.h"
#include "scope.h"
#include "call.h"
#include "hash_table.h"

enum assign_rval_type {
	ASSIGN_RVALUE_EXP,
	ASSIGN_RVALUE_SCOPE,
	ASSIGN_RVALUE_ASSIGN,
	ASSIGN_RVALUE_CALL,
	ASSIGN_RVALUE_FN
};

struct assign {
	struct id_list* id_list;
	enum assign_rval_type type;
	union {
		struct exp* exp;
		struct scope* scope;
		struct assign* assign;
		struct call* call;
		struct func* fn;
	} rval;
};


struct assign* Assign(struct id_list* ids, enum assign_rval_type t, void* value);
uint8_t validate_assign(struct assign* a, struct hash_table* sym_table, int current_scope);
void assign_add_tac(struct assign* a, int r);
void assign_free(struct assign* a);


#endif /* ASSIGN_H */
