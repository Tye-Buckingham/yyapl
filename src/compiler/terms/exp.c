#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tac.h"
#include "exp.h"
#include "call.h"
#include "inner_exp.h"
#include "array_index.h"
#include "symbol.h"
#include "hash_table.h"


struct exp* Exp(struct inner_exp* ie)
{
	struct exp* node = (struct exp*)malloc(sizeof(struct exp));
	node->inner = ie;

	struct tac* cmp = Tac();
	cmp->op = strdup("[==]");

	switch (ie->kind) {
	case EXP_ID:
		cmp->l = strdup(ie->u.id.sym->entry.name);
		break;
	default:
		tac_printf(&cmp->l, "%s_%%tr%d", ie->type, get_curr_reg(ie->type));
		break;
	}
	tac_printf(&cmp->r, "$%d", 0);
	cmp->next = NULL;
	node->cmp = cmp;

	struct tac* l_false = Tac();
	l_false->op = strdup("[je]");
	tac_printf(&l_false->l, "Lfalse_%d", label_counter);

	l_false->r = strdup("");
	l_false->next = NULL;
	node->l_false = l_false;

	return node;
}

char* exp_get_type(struct exp* e)
{
	return e->inner->type;
}

void exp_add_tac(struct exp* e, int r)
{
	struct tac* tac = Tac();

	struct tac* reset_reg = Tac();
	char* type = exp_get_type(e);
	if (strcmp(type, "real") == 0) {
		tac_printf(&reset_reg->r, "$x%lf", 0.0);
	} else {
		tac_printf(&reset_reg->r, "$%d", 0);
	}
	tac_printf(&reset_reg->l, "%s_%%tr%d", type, r);

	reset_reg->op = strdup("=");
	e->res_reg = r;

	tac_add(reset_reg);

	switch (e->inner->kind) {
	case EXP_GROUP:
	case EXP_BINOP:
		inner_exp_add_tac(e->inner, r, NULL);
		tac_free(tac);
		break;
	case EXP_CALL:
		call_add_tac(e->inner->u.call);
		tac_printf(&tac->l, "%s_%%tr%d", e->inner->type, r);
		tac_printf(&tac->r, "%s_%%tr%d", e->inner->type, get_ret_reg());
		tac->op = strdup("=");
		tac_add(tac);
		break;
	case EXP_ID:
		tac_printf(&tac->l, "%s_%%tr%d", e->inner->type, r);
		if (e->inner->u.id.sym->type == SYMBOL_FUNC) {
			tac->op = strdup("=&");
		} else {
			tac->op = strdup("=");
		}
		if (e->inner->u.id.offset->type == AI_INT &&
		    e->inner->u.id.offset->u.num == 0) {
			tac_printf(&tac->r, "%s", e->inner->u.id.sym->entry.name);
		}
		else if (e->inner->u.id.offset->type == AI_EXP)
		{
			tac_printf(&tac->r, "%s+%s%s",
				   e->inner->u.id.sym->entry.name,
				   e->inner->u.id.offset->u.reg,
				   sym_get_type(e->inner->u.id.sym));
		}
		else
		{
			tac_printf(&tac->r, "%s+%d%s",
				   e->inner->u.id.sym->entry.name,
				   e->inner->u.id.offset->u.num,
				   sym_get_type(e->inner->u.id.sym));
		}
		tac_add(tac);
		break;
	case EXP_INT:
		tac_printf(&tac->r, "$%d", e->inner->u.int_val);
		tac_printf(&tac->l, "int_%%tr%d", r);
		tac->op = strdup("=");
		tac_add(tac);
		break;
	case EXP_BYTE:
		tac_printf(&tac->r, "$%d", e->inner->u.byte_val);
		tac_printf(&tac->l, "byte_%%tr%d", r);
		tac->op = strdup("=");
		tac_add(tac);
		break;
	case EXP_REAL:
		tac_printf(&tac->r, "$x%lf", e->inner->u.real_val);
		tac_printf(&tac->l, "real_%%tr%d", r);
		tac->op = strdup("=");
		tac_add(tac);
		break;
	case EXP_STRING:
		tac_printf(&tac->r, "$%s", e->inner->u.string_val);
		tac_printf(&tac->l, "string_%%tr%d", r);
		tac->op = strdup("=");
		tac_add(tac);
		break;
	}


	return;
}

void exp_free(struct exp* e)
{
	inner_exp_free(e->inner);
	free(e);
	return;
}
