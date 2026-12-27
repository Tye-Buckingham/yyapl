#include "exit.h"

#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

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

struct call* Exit(struct arg* al)
{
	struct arg* head = al;
	int cnt = 0;
	while (head != NULL) {
		cnt++;
		head = head->base.next;
	}
	if (cnt != 1) {
		comperror("'exit' only takes 1 parameter");
		return NULL;
	}

	struct symbol* exit = Symbol("__exit__", current_scope, SYMBOL_FUNC, Declare(0, "void", 1));
	struct param* pl = Param("byte", "__exit_code__", 0, 0, 1);
	pl->base.next = NULL;

	exit = sym_make_func(exit, pl);
	param_list_free(pl);

	if (type_check_call_args(al, exit) != 0) {
		comperror("'exit' requires byte arg");
		call_free(Call(al, exit));
		return NULL;
	}
	ht_add(sym_table, (struct entry*)exit);
	return Call(al, exit);
}

void exit_add_tac(struct call* e)
{
	struct arg* a = e->args;

	struct tac* args_tac = Tac();

	args_tac->op = strdup("=");
	switch (a->kind) {
	case ARG_EXP:
		exp_add_tac(a->u.exp, 0);
		tac_printf(&args_tac->l, "%s_%%tr%d", exp_get_type(a->u.exp), get_exit_reg());
		tac_printf(&args_tac->r, "%s_%%tr%d", exp_get_type(a->u.exp), a->u.exp->res_reg);
		break;
	case ARG_ID:
		tac_printf(&args_tac->l, "%s_%%tr%d", sym_get_type(a->u.id.sym), get_exit_reg());
		args_tac->r = strdup(a->u.id.sym->entry.name);
		break;
	case ARG_CALL:
		fprintf(stderr, "exit: call arguments are not supported\n");
		exit(1);
	}
	tac_add(args_tac);

	struct tac* tac = Tac();
	tac->op = strdup("call");
	tac->r = strdup("(null)");
	tac->l = strdup(e->name->entry.name);
	tac_add(tac);
	return;
}
