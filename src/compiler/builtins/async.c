#include "async.h"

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

struct call* Async(struct call* call)
{
	struct arg* head = call->args;
	int cnt = 0;
	while (head != NULL) {
		cnt++;
		head = head->base.next;
	}
	if (cnt != 0) {
		comperror("'async' function calls take 0 args");
		return NULL;
	}

	return call;
}

static int store_regs(void)
{
	char* type = "int";
	int curr = get_curr_reg(type);

	// rdi (&func)
	if (curr >= 0) {
		struct tac* func = Tac();
		func->op = strdup("=");
		tac_printf(&func->l, "_store_%d", 0);
		tac_printf(&func->r, "%s_%%tr%d", type, 0);
		struct symbol* func_sym = Symbol(func->l, current_scope, SYMBOL_VAR,
						 Declare(0, type, 1));
		stack_add_symbol(func_sym);
		ht_add(sym_table, (struct entry*)func_sym);
		tac_add(func);
	}

	// rsi (&arg)
	if (curr >= 1) {
		struct tac* arg = Tac();
		arg->op = strdup("=");
		tac_printf(&arg->l, "_store_%d", 1);
		tac_printf(&arg->r, "%s_%%tr%d", type, 1);
		struct symbol* arg_sym = Symbol(arg->l, current_scope, SYMBOL_VAR,
						Declare(0, type, 1));
		stack_add_symbol(arg_sym);
		ht_add(sym_table, (struct entry*)arg_sym);
		tac_add(arg);
	}

	if (curr >= 2) {
		// rdx (&ctid)
		struct tac* ctid = Tac();
		ctid->op = strdup("=");
		tac_printf(&ctid->l, "_store_%d", 1);
		tac_printf(&ctid->r, "%s_%%tr%d", type, 1);
		struct symbol* ctid_sym = Symbol(ctid->l, current_scope, SYMBOL_VAR,
						 Declare(0, type, 1));
		stack_add_symbol(ctid_sym);
		ht_add(sym_table, (struct entry*)ctid_sym);
		tac_add(ctid);
	}

	return curr;
}

static void restore_regs(int regs)
{
	int curr = regs;
	char* type = "int";

	// rdi (&func)
	if (curr >= 0) {
		struct tac* fp = Tac();
		fp->op = strdup("=");
		tac_printf(&fp->l, "%s_%%tr%d", type, 0);
		tac_printf(&fp->r, "_store_%d", 0);
		tac_add(fp);
	}

	// rsi (&arg)
	if (curr >= 1) {
		struct tac* arg = Tac();
		arg->op = strdup("=");
		tac_printf(&arg->l, "%s_%%tr%d", type, 1);
		tac_printf(&arg->r, "_store_%d", 1);
		tac_add(arg);
	}

	// rdx (&ctid)
	if (curr >= 2) {
		struct tac* ctid = Tac();
		ctid->op = strdup("=");
		tac_printf(&ctid->l, "%s_%%tr%d", type, 1);
		tac_printf(&ctid->r, "_store_%d", 1);
		tac_add(ctid);
	}

	return;
}

void async_add_tac(struct call* async)
{
	int to_restore = store_regs();

	struct tac* fp_arg = Tac();
	fp_arg->op = strdup("=&");
	fp_arg->r = strdup(async->name->entry.name);
	tac_printf(&fp_arg->l, "int_%%pr%d", 0);

	struct tac* arg_arg = Tac();
	arg_arg->op = strdup("=");
	arg_arg->r = strdup("$0");  // NULL for now
	tac_printf(&arg_arg->l, "int_%%pr%d", 1);

	struct tac* inc_ctid_indx = Tac();
	inc_ctid_indx->op = strdup("+");
	inc_ctid_indx->r = strdup("$1");
	inc_ctid_indx->l = strdup("_async_ctids_cnt");

	// load ctid_cnt into reg
	struct tac* ctid_arg = Tac();
	ctid_arg->op = strdup("=");
	ctid_arg->r = strdup("_async_ctids_cnt");
	tac_printf(&ctid_arg->l, "int_%%tr%d", get_ret_reg());

	// set to 0
	struct tac* ctid_init = Tac();
	ctid_init->op = strdup("=");
	ctid_init->r = strdup("$0");
	tac_printf(&ctid_init->l, "_async_ctids+%s", ctid_arg->l);

	struct tac* ctid_indx = Tac();
	ctid_indx->op = strdup("=&");
	tac_printf(&ctid_indx->r, "_async_ctids+%s", ctid_arg->l);
	tac_printf(&ctid_indx->l, "int_%%pr%d", 2);

	struct tac* call = Tac();
	call->op = strdup("call");
	call->r = strdup("(null)");
	call->l = strdup("_async_thread_create");


	tac_add(fp_arg);
	tac_add(arg_arg);
	tac_add(ctid_init);
	tac_add(ctid_arg);
	tac_add(ctid_indx);
	tac_add(call);
	tac_add(inc_ctid_indx);

	restore_regs(to_restore);

	return;
}
