#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef UNIT_TEST
#include "mock.h"
#endif /* UNIT_TEST */

#include "type_checker.h"
#include "hash_table.h"

#include "terms.h"

#include "errormsg.h"

static int compare_arg_to_param(struct arg* a, struct param* p)
{
	char err[256] = { 0 };
	char* arg_type = arg_get_type(a);
	char* param_type = p->base.type;
	if (strcmp(arg_type, param_type) != 0) {
		snprintf(
			err,
			sizeof(err),
			"Error: type mistmatch in func call given '%s' but requires '%s'",
			arg_type,
			param_type);
		comperror(err);
		return 1;
	}
	return 0;
}

static int compare_type_lists(struct type_list* a, struct type_list* b)
{
	int i = 1;
	int num_a = 0;
	int num_b = 0;
	char err[256] = { 0 };
	if (a && !b) {
		snprintf(
			err,
			sizeof(err),
			"Error: r is of type void but l isn't");
		comperror(err);
		return 1;
	}

	if (b && !a) {
		snprintf(
			err,
			sizeof(err),
			"Error: l is of type void but r isn't");
		comperror(err);
		return 1;
	}

	while (a && b) {
		if(strcmp(a->type, b->type) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: arg in position %d type mis-match %s != %s",
				i,
				b->type,
				a->type);
			comperror(err);
			return 1;
		}
		a = a->next;
		b = b->next;
		num_a++;
		num_b++;
	}

	while (a) {
		a = a->next;
		num_a++;
	}

	while (b) {
		b = b->next;
		num_b++;
	}

	if (num_a != num_b) {
		snprintf(
			err,
			sizeof(err),
			"Error: requires %d args but %d were given",
			num_b,
			num_a);
		comperror(err);
		return 1;
	}
	return 0;

}

int type_check_call_args(struct arg* arg, struct symbol* s)
{
	struct param* param = s->params;

	switch (s->type) {
	case SYMBOL_FUNC:
		return compare_type_lists((struct type_list*)arg, (struct type_list*)s->params);
	case SYMBOL_VAR:
		return compare_type_lists((struct type_list*)arg, s->prototype->type_list);
	}

	return 1;

}

int type_check_scope_ret_func(struct symbol* func, struct scope* s)
{
	char err[256];
	char* s_t = scope_get_ret_type(s);

	char* fd_t = sym_get_ret_type(func);
	if (strcmp(s_t, fd_t) != 0) {
		snprintf(
			err,
			sizeof(err),
			"Error: returning type %s from func () -> %s",
			s_t,
			fd_t);
		comperror(err);
		return 1;
	}
	return 0;
}

static int type_check_id_list_exp(struct id_list* il, struct exp* e)
{
	char err[256];
	int i = 1;
	const struct id_list* ids = il;

	while (ids) {
		struct symbol* sym = ids->id;
		const char* id_type = sym_get_type(sym);
		const char* exp_type = exp_get_type(e);
		if (strcmp(id_type, exp_type) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: trying to assign %s to type %s in position %d\n",
				exp_type,
				id_type,
				i);
			comperror(err);
			return 1;
		}
		if (strcmp(id_type, "fn") == 0 &&
			e->inner->kind == EXP_ID) {
			if (!sym->prototype->ret_type ||
			    !sym->prototype->type_list) {
				prototype_free(sym->prototype);
				sym->prototype = prototype_cpy(e->inner->u.id.sym->prototype);
			}
		}
		ids = ids->next;
		i++;
	}

	return 0;
}

static int type_check_id_list_scope(struct id_list* il, struct scope* s)
{
	char err[256];
	int i = 1;
	const struct id_list* ids = il;
	while (ids) {
		struct symbol* sym = ids->id;
		const char* scope_type  = scope_get_ret_type(s);
		const char* id_type = sym_get_type(sym);
		if (strcmp(id_type, scope_type) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: trying to assign %s to type %s in position %d\n",
				scope_type,
				id_type,
				i);
			comperror(err);
			return 1;
		}
		ids = ids->next;
		i++;
	}

	return 0;
}

static int type_check_id_list_assign(struct id_list* il, struct assign* a)
{
	char err[256];
	int i = 1;
	const struct id_list* l_ids = il;
	const struct id_list* r_ids = a->id_list;
	while (l_ids && r_ids) {
		struct symbol* l_sym = l_ids->id;
		struct symbol* r_sym = r_ids->id;
		const char* l_type  = sym_get_type(l_sym);
		const char* r_type = sym_get_type(r_sym);
		if (strcmp(l_type, r_type) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: trying to assign %s to type %s in position %d\n",
				l_type,
				r_type,
				i);
			comperror(err);
			return 1;
		}
		l_ids = l_ids->next;
		r_ids = r_ids->next;
		i++;
	}

	if (l_ids) {
		snprintf(
			err,
			sizeof(err),
			"Error: too few ids in assigment\n");
		comperror(err);
		return 1;
	}
	if (r_ids) {
		snprintf(
			err,
			sizeof(err),
			"Error: too many ids in assigment\n");
		comperror(err);
		return 1;
	}

	return 0;
}

static int type_check_id_list_call(struct id_list* il, struct call* c)
{
	char err[256];
	int i = 1;
	const struct id_list* ids = il;
	while (ids) {
		struct symbol* s = ids->id;
		const char* id_type = s->declare->type;
		if (strcmp(id_type, "fn") == 0) {
			id_type = s->prototype->ret_type;
		}
		const char* call_type  = call_get_type(c);
		if (strcmp(id_type, call_type) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: trying to assign %s to type %s in position %d\n",
				call_type,
				id_type,
				i);
			comperror(err);
			return 1;
		}
		ids = ids->next;
		i++;
	}

	return 0;
}

static int compare_proto_to_func(struct prototype* p, struct func* f)
{
	char err[256] = { 0 };

	struct type_list* p_types = p->type_list;
	struct param* params = f->symbol->params;

	char* p_ret = p->ret_type;
	char* f_ret = sym_get_ret_type(f->symbol);

	if (strcmp(f_ret, p_ret) != 0) {
			snprintf(
				err,
				sizeof(err),
				"Error: function assignment has wrong return type %s, needs %s\n",
				f_ret,
				p_ret);
			comperror(err);
			return 1;
	}

	return compare_type_lists((struct type_list*)params, p_types);
}

static int type_check_id_list_func(struct id_list* il, struct func* f)
{
	char err[256];
	int i = 1;
	const struct id_list* ids = il;
	struct param* pl = f->symbol->params;

	while (ids) {
		struct symbol* s = ids->id;
		if (compare_proto_to_func(ids->id->prototype, f) != 0) {
			return 1;
		}
		pl = pl->base.next;
		ids = ids->next;
		i++;
	}

	return 0;
}

int type_check_assignment(struct assign* a)
{
	char err[256];
	switch (a->type) {
	case ASSIGN_RVALUE_EXP:
		return type_check_id_list_exp(a->id_list, a->rval.exp);
	case ASSIGN_RVALUE_SCOPE:
		return type_check_id_list_scope(a->id_list, a->rval.scope);
	case ASSIGN_RVALUE_ASSIGN:
		return type_check_id_list_assign(a->id_list, a->rval.assign);
	case ASSIGN_RVALUE_CALL:
		return type_check_id_list_call(a->id_list, a->rval.call);
	case ASSIGN_RVALUE_FN:
		return type_check_id_list_func(a->id_list, a->rval.fn);
	default:
		snprintf(
			err,
			sizeof(err),
			"Error: unknown assignment type\n");
		comperror(err);
		return 0;
	}

}
