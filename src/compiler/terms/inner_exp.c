#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "inner_exp.h"
#include "array_index.h"
#include "symbol.h"
#include "call.h"
#include "tac.h"
#include "hash_table.h"

extern void comperror(char* s);

struct inner_exp* make_id_exp(struct symbol* sym, char* type, struct array_index* id_offset)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_ID;
	e->u.id.sym = sym;
	e->u.id.offset = id_offset;
	e->type = strdup(type);
	return e;
}

struct inner_exp* make_call_exp(struct call* c)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_CALL;
	e->u.call = c;
	e->type = strdup(call_get_type(c));
	return e;
}

struct inner_exp* make_int_exp(int val)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_INT;
	e->u.int_val = val;
	e->type = strdup("int");
	return e;
}

struct inner_exp* make_byte_exp(unsigned char val)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_BYTE;
	e->u.byte_val = val;
	e->type = strdup("byte");
	return e;
}

struct inner_exp* make_real_exp(double val)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_REAL;
	e->u.real_val = val;
	e->type = strdup("real");
	return e;
}

struct inner_exp* make_string_exp(char* s)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_STRING;
	e->u.string_val = strdup(s);
	e->type = strdup("str");
	return e;
}

struct inner_exp* make_binop_exp(enum binop_kind op, struct inner_exp* l, struct inner_exp* r)
{
	char err[256];
	struct inner_exp* e = malloc(sizeof(struct inner_exp));
	e->kind = EXP_BINOP;
	e->u.binop.op = op;

	if (strcmp(l->type, r->type) != 0) {
		snprintf(
			err,
			sizeof(err),
			"Error: cannot op with %s and %s",
			l->type,
			r->type);
		comperror(err);
		free(e);
		return NULL;
	}

	e->type = strdup(l->type);
	e->u.binop.left = l;
	e->u.binop.right = r;
	return e;
}

struct inner_exp* make_group_exp(struct inner_exp* inner)
{
	struct inner_exp* e = (struct inner_exp*)malloc(sizeof(struct inner_exp));
	e->kind = EXP_GROUP;
	e->u.inner = inner;
	e->type = strdup(inner->type);  // TODO: grouping must result in type
	return e;
}

void inner_exp_add_tac(struct inner_exp* e, int r, struct tac* tac)
{
	switch (e->kind) {
	case EXP_GROUP:
		int new_r = r + 1;

		struct tac* reset_reg = Tac();
		if (strcmp(e->type, "real") == 0) {
			tac_printf(&reset_reg->r, "$x%lf", 0.0);
		} else {
			tac_printf(&reset_reg->r, "$%d", 0);
		}
		tac_printf(&reset_reg->l, "%s_%%tr%d", e->type, new_r);
		reset_reg->op = strdup("=");
		tac_add(reset_reg);

		tac_printf(&tac->l, "%s_%%tr%d", e->type, r);
		tac_printf(&tac->r, "%s_%%tr%d", e->type, new_r);

		inner_exp_add_tac(e->u.inner, new_r, tac);

		tac_add(tac);

		break;
	case EXP_BINOP:
		struct tac* l_tac = Tac();

		l_tac->op = strdup("=");

		inner_exp_add_tac(e->u.binop.left, r, l_tac);

		struct tac* r_tac = Tac();
		switch (e->u.binop.op) {
		case BINOP_PLUS:
			r_tac->op = strdup("+");
			break;
		case BINOP_MINUS:
			r_tac->op = strdup("-");
			break;
		case BINOP_DIVIDE:
			r_tac->op = strdup("/");
			break;
		case BINOP_MULTIPLY:
			r_tac->op = strdup("*");
			break;
		case BINOP_LSHIFT:
			r_tac->op = strdup("<<");
			break;
		case BINOP_RSHIFT:
			r_tac->op = strdup(">>");
			break;
		}
		inner_exp_add_tac(e->u.binop.right, r, r_tac);
		break;
	case EXP_CALL:
		call_add_tac(e->u.call);
		tac_printf(&tac->l, "%s_%%tr%d", e->type, r);
		tac_printf(&tac->r, "%s_%%tr%d", e->type, get_ret_reg());
		tac_add(tac);
		break;
	case EXP_ID:
		tac_printf(&tac->l, "%s_%%tr%d", e->type, r);
		if (e->u.id.offset->type == AI_INT &&
			e->u.id.offset->u.num == 0) {
			tac_printf(&tac->r, "%s", e->u.id.sym->entry.name);
		}
		else if (e->u.id.offset->type == AI_EXP)
		{
			tac_printf(&tac->r, "%s+%s%s",
				   e->u.id.sym->entry.name,
				   e->u.id.offset->u.reg,
				   sym_get_type(e->u.id.sym));
		}
		else
		{
			tac_printf(&tac->r, "%s+%d%s",
				   e->u.id.sym->entry.name,
				   e->u.id.offset->u.num,
				   sym_get_type(e->u.id.sym));
		}
		tac_add(tac);
		break;
	case EXP_INT:
		tac_printf(&tac->r, "$%d", e->u.int_val);
		tac_printf(&tac->l,  "int_%%tr%d", r);
		tac_add(tac);
		break;
	case EXP_BYTE:
		tac_printf(&tac->r,  "$%d", e->u.byte_val);
		tac_printf(&tac->l, "byte_%%tr%d", r);
		tac_add(tac);
		break;
	case EXP_REAL:
		tac_printf(&tac->r, "$x%lf", e->u.real_val);
		tac_printf(&tac->l, "real_%%tr%d", r);
		tac_add(tac);
		break;
	case EXP_STRING:
		tac_printf(&tac->r, "$%s", e->u.string_val);
		tac_printf(&tac->l, "string_%%tr%d", r);
		tac_add(tac);
		break;
	}


	return;
}

void inner_exp_free(struct inner_exp* e)
{
	switch (e->kind) {
	case EXP_GROUP:
		inner_exp_free(e->u.inner);
		break;
	case EXP_BINOP:
		inner_exp_free(e->u.binop.left);
		inner_exp_free(e->u.binop.right);
		break;
	case EXP_ID:
		//free(e->u.id->name);
		break;
	case EXP_CALL:
		call_free(e->u.call);
		break;
	case EXP_INT:
	case EXP_BYTE:
	case EXP_REAL:
		break;
        case EXP_STRING:
		free(e->u.string_val);
		break;
	}
	free(e->type);
	free(e);
	return;

}
