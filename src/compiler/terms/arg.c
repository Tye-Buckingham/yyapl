#include "arg.h"

#include <stdlib.h>
#include <string.h>

#include "exp.h"
#include "symbol.h"
#include "call.h"

char* arg_get_type(struct arg* a)
{
	char* type = NULL;

	switch (a->kind) {
	case ARG_CALL:
		type = call_get_type(a->u.call);
		break;
	case ARG_EXP:
		type = exp_get_type(a->u.exp);
		break;
	case ARG_ID:
		type = sym_get_type(a->u.id.sym);
		break;
	}
	return type;
}

struct arg* make_arg_sym(struct symbol* s, struct array_index* offset)
{
	struct arg* a = (struct arg*)malloc(sizeof(struct arg));
	a->kind = ARG_ID;
	a->base.next = NULL;
	a->u.id.sym = s;
	a->u.id.offset = offset;
	a->base.type = strdup(arg_get_type(a));
	return a;
}

struct arg* make_arg_exp(struct exp* e)
{
	struct arg* a = (struct arg*)malloc(sizeof(struct arg));
	a->kind = ARG_EXP;
	a->base.next = NULL;
	a->u.exp = e;
	a->base.type = strdup(arg_get_type(a));
	return a;
}

struct arg* make_arg_call(struct call* c)
{
	struct arg* a = (struct arg*)malloc(sizeof(struct arg));
	a->kind = ARG_CALL;
	a->base.next = NULL;
	a->u.call = c;
	a->base.type = strdup(arg_get_type(a));
	return a;
}

void arg_free(struct arg* a)
{
	switch (a->kind) {
	case ARG_CALL:
		call_free(a->u.call);
		break;
	case ARG_EXP:
		exp_free(a->u.exp);
		break;
	case ARG_ID:
		// sym_free(a->sym);
		break;
	}
	free(a->base.type);
	free(a);
	return;
}
