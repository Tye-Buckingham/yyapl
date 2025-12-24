#include "await.h"

#include <stddef.h>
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

struct await* Await(void)
{
	struct await* await = (struct await*)calloc(1, sizeof(struct await));
	return await;
}

static int store_regs(void)
{
	char* type = "int";
	int curr = get_curr_reg(type);

	// rdi (&count)
	if (curr >= 0) {
		struct tac* count = Tac();
		count->op = strdup("=");
		tac_printf(&count->l, "_store_%d", 0);
		tac_printf(&count->r, "%s_%%tr%d", type, 0);
		struct symbol* count_sym = Symbol(count->l, current_scope, SYMBOL_VAR,
						 Declare(0, type, 1));
		stack_add_symbol(count_sym);
		ht_add(sym_table, (struct entry*)count_sym);
		tac_add(count);
	}

	// rsi (&table base)
	if (curr >= 1) {
		struct tac* base = Tac();
		base->op = strdup("=");
		tac_printf(&base->l, "_store_%d", 1);
		tac_printf(&base->r, "%s_%%tr%d", type, 1);
		struct symbol* base_sym = Symbol(base->l, current_scope, SYMBOL_VAR,
						Declare(0, type, 1));
		stack_add_symbol(base_sym);
		ht_add(sym_table, (struct entry*)base_sym);
		tac_add(base);
	}


	return curr;
}

static void restore_regs(int regs)
{
	int curr = regs;
	char* type = "int";

	// rdi (&count)
	if (curr >= 0) {
		struct tac* count = Tac();
		count->op = strdup("=");
		tac_printf(&count->l, "%s_%%tr%d", type, 0);
		tac_printf(&count->r, "_store_%d", 0);
		tac_add(count);
	}

	// rsi (&base)
	if (curr >= 1) {
		struct tac* base = Tac();
		base->op = strdup("=");
		tac_printf(&base->l, "%s_%%tr%d", type, 1);
		tac_printf(&base->r, "_store_%d", 1);
		tac_add(base);
	}

	return;
}

void await_add_tac(void)
{
	int to_restore = store_regs();

	struct tac* count_arg = Tac();
	count_arg->op = strdup("=");
	count_arg->r = strdup("_async_ctids_cnt");
	tac_printf(&count_arg->l, "int_%%pr%d", 0);

	struct tac* base_arg = Tac();
	base_arg->op = strdup("=&");
	base_arg->r = strdup("_async_ctids");
	tac_printf(&base_arg->l, "int_%%pr%d", 1);

	struct tac* call = Tac();
	call->op = strdup("call");
	call->r = strdup("(null)");
	call->l = strdup("_await_all");

	tac_add(count_arg);
	tac_add(base_arg);
	tac_add(call);

	restore_regs(to_restore);

	return;
}
