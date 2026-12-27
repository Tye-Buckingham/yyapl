#include "real2int.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "call.h"
#include "symbol.h"
#include "declare.h"
#include "arg_list.h"
#include "param.h"
#include "param_list.h"
#include "arg.h"
#include "exp.h"
#include "tac.h"
#include "type_checker.h"
#include "hash_table.h"

extern struct hash_table* sym_table;

extern void comperror(char* s);

struct call* Real2int(struct arg* al)
{
	struct arg* head = al;
	int cnt = 0;
	while (head != NULL) {
		cnt++;
		head = head->base.next;
	}
	if (cnt != 1) {
		comperror("'real2int' only takes 1 parameter");
		return NULL;
	}

	struct symbol* real2int = Symbol("__real2int__", current_scope, SYMBOL_FUNC, Declare(0, "int", 1));
	struct param* pl = Param("real", "__real2int_int__", 0, 0, 1);
	pl->base.next = NULL;

	real2int = sym_make_func(real2int, pl);
	param_list_free(pl);

	if (type_check_call_args(al, real2int) != 0) {
		comperror("'real2int' requires real arg");
		call_free(Call(al, real2int));
		return NULL;
	}
	ht_add(sym_table, (struct entry*)real2int);
	return Call(al, real2int);
}

void real2int_add_tac(struct call* r2i)
{
	struct arg* a = r2i->args;

	struct tac* args_tac = Tac();

	args_tac->op = strdup("r2i");
	switch (a->kind) {
	case ARG_EXP:
		exp_add_tac(a->u.exp, 0);
		tac_printf(&args_tac->l, "%s_%%tr%d", "int", get_ret_reg());
		tac_printf(&args_tac->r, "%s_%%tr%d", exp_get_type(a->u.exp), a->u.exp->res_reg);
		break;
	case ARG_ID:
		tac_printf(&args_tac->l, "%s_%%tr%d", "int", get_ret_reg());
		args_tac->r = strdup(a->u.id.sym->entry.name);
		break;
	case ARG_CALL:
		fprintf(stderr, "real2int: call arguments are not supported\n");
		exit(1);
	}
	tac_add(args_tac);

	return;
}
