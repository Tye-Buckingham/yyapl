#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "assign.h"
#include "symbol.h"
#include "func.h"
#include "array_index.h"
#include "errormsg.h"
#include "tac.h"

struct assign* Assign(struct id_list* ids, enum assign_rval_type t, void* value)
{
	struct assign* a = malloc(sizeof(struct assign));
	if (!a) {
		fprintf(stderr, "malloc failed\n");
		exit(1);
	}

	a->id_list = ids;
	a->type = t;

	switch (t) {
        case ASSIGN_RVALUE_EXP:
		a->rval.exp = (struct exp*)value;
		break;
        case ASSIGN_RVALUE_SCOPE:
		a->rval.scope = (struct scope*)value;
		break;
        case ASSIGN_RVALUE_ASSIGN:
		a->rval.assign = (struct assign*)value;
		break;
        case ASSIGN_RVALUE_CALL:
		a->rval.call = (struct call*)value;
		break;
        case ASSIGN_RVALUE_FN:
		a->rval.fn = (struct func*)value;
		break;
        default:
		fprintf(stderr, "Unknown assign rval type\n");
		free(a);
		return NULL;
	}
	return a;
}

uint8_t validate_assign(struct assign* a, struct hash_table* sym_table, int current_scope)
{
	char err[256];

	if (!a) {
		comperror("Internal error: null assign node");
		return 1;
	}
	struct id_list* id_list = a->id_list;
	if (id_list == NULL) {
		snprintf(err, sizeof(err), "Error: head of id_list is null");
		comperror(err);
		return 1;
	}

	return 0;

}

void assign_add_tac(struct assign* a, int r)
{
	struct id_list* ids = a->id_list;
	while (ids != NULL) {
		struct tac* t = Tac();
		if (ids->id_offset->type == AI_INT &&
			ids->id_offset->u.num == 0)
		{
			t->l = strdup(ids->id->entry.name);
		}
		else if (ids->id_offset->type == AI_EXP)
		{
			tac_printf(&t->l, "%s+%s%s",
				   ids->id->entry.name,
				   ids->id_offset->u.reg,
				   sym_get_type(ids->id));
		}
		else
		{
			tac_printf(&t->l, "%s+%d%s",
				   ids->id->entry.name,
				   ids->id_offset->u.num,
				   sym_get_type(ids->id));
		}

		switch (a->type) {
		case ASSIGN_RVALUE_FN:
			t->op = strdup("=&");
			tac_printf(&t->r, "%s", a->rval.fn->symbol->entry.name);
			break;
		default:
			t->op = strdup("=");
			tac_printf(&t->r, "%s_%%tr%d", sym_get_type(ids->id), r);
			break;
		}
		tac_add(t);
		ids = ids->next;
	}
	return;
}

void assign_free(struct assign* a)
{
	id_list_free(a->id_list);
	switch (a->type) {
        case ASSIGN_RVALUE_EXP:
		exp_free(a->rval.exp);
		break;
        case ASSIGN_RVALUE_SCOPE:
		scope_free(a->rval.scope);
		break;
        case ASSIGN_RVALUE_ASSIGN:
		assign_free(a->rval.assign);
		break;
        case ASSIGN_RVALUE_CALL:
		call_free(a->rval.call);
		break;
        case ASSIGN_RVALUE_FN:
		func_free(a->rval.fn);
		break;
	}
	free(a);
	return;
}
