#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "ret.h"
#include "call.h"
#include "symbol.h"
#include "exp.h"
#include "array_index.h"
#include "tac.h"
#include "hash_table.h"


struct ret* make_ret_sym(struct symbol* s, struct array_index* s_offset)
{
	struct ret* r = (struct ret*)malloc(sizeof(struct ret));
	r->kind = RET_SYM;
	r->u.id.sym = s;
	r->u.id.offset = s_offset;
	return r;
}

struct ret* make_ret_exp(struct exp* e)
{
	struct ret* r = (struct ret*)malloc(sizeof(struct ret));
	r->kind = RET_EXP;
	r->u.exp = e;
	return r;
}

struct ret* make_ret_call(struct call* c)
{
	struct ret* r = (struct ret*)malloc(sizeof(struct ret));
	r->kind = RET_CALL;
	r->u.call = c;
	return r;
}

struct ret* make_ret_null(void)
{
	struct ret* r = (struct ret*)malloc(sizeof(struct ret));
	r->kind = RET_NULL;
	r->u.call = NULL;
	return r;
}

void ret_add_tac(struct ret* r)
{
	struct tac* tac = Tac();
	tac->op = strdup("=");

	switch (r->kind) {
	case RET_EXP:
		tac_printf(&tac->l, "%s_%%tr%d", exp_get_type(r->u.exp), get_ret_reg());
		tac_printf(&tac->r, "%s_%%tr%d", exp_get_type(r->u.exp), r->u.exp->res_reg);
		break;
	case RET_CALL:
		tac_printf(&tac->l, "%s_%%tr%d", call_get_type(r->u.call), get_ret_reg());
		tac_printf(&tac->r, "%s_%%tr%d", call_get_type(r->u.call), get_ret_reg());
		break;
	case RET_SYM:
		tac_printf(&tac->l, "%s_%%tr%d", sym_get_type(r->u.id.sym), get_ret_reg());
		if (r->u.id.offset->type == AI_INT &&
		    r->u.id.offset == 0) {
			tac_printf(&tac->r, "%s", r->u.id.sym->entry.name);
		}
		else if (r->u.id.offset->type == AI_EXP)
		{
			tac_printf(&tac->r, "%s+%s%s",
				   r->u.id.sym->entry.name,
				   r->u.id.offset->u.reg,
				   sym_get_type(r->u.id.sym));
		}
		else
		{
			tac_printf(&tac->r, "%s+%d%s",
				   r->u.id.sym->entry.name,
				   r->u.id.offset->u.num,
				   sym_get_type(r->u.id.sym));
		}
		break;
	case RET_NULL:
		tac_printf(&tac->l, "int_%%tr%d", get_ret_reg());
		tac->r = strdup("$0");
		break;
	}
	tac_add(tac);
	return;
}

void ret_free(struct ret* r)
{
	switch (r->kind) {
	case RET_EXP:
		exp_free(r->u.exp);
		break;
	case RET_SYM:
		//sym_free(r->u.id.sym);
		break;
	case RET_CALL:
		call_free(r->u.call);
		break;
	case RET_NULL:
		break;
	}
	free(r);
}
