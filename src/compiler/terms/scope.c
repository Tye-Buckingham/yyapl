#include <stdlib.h>
#include <stdio.h>

#include "scope.h"
#include "symbol.h"
#include "exp.h"
#include "call.h"
#include "stm_list.h"
#include "stm.h"
#include "ret.h"


struct scope* Scope(struct stm_list* sl, struct ret* r)
{
	struct scope* s = (struct scope*)malloc(sizeof(struct scope));
	s->stm_list = sl;
	s->ret = r;
	return s;
}

char* scope_get_ret_type(struct scope* s)
{
	struct ret* r = s->ret;
	if (!r) {
		return "void";
	}
	switch (r->kind) {
	case RET_EXP:
		return exp_get_type(r->u.exp);
	case RET_SYM:
		return sym_get_type(r->u.id.sym);
	case RET_CALL:
		return call_get_type(r->u.call);
	case RET_NULL:
		return "void";
	default:
		fprintf(stderr, "Unknown scope type\n");
		exit(1);
	}
}

void scope_free(struct scope* s)
{
	if (s->ret) {
		ret_free(s->ret);
	}
	stm_list_free(s->stm_list);
	free(s);
	return;
}
