#include "copy.h"

#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

#include "call.h"
#include "symbol.h"
#include "declare.h"
#include "arg_list.h"
#include "id_list.h"
#include "param.h"
#include "param_list.h"
#include "arg.h"
#include "exp.h"
#include "tac.h"
#include "type_checker.h"

#include "hash_table.h"

extern struct hash_table* sym_table;

extern void comperror(char* s);

struct call* Copy(struct arg* al)
{
	struct arg* head = al;
	int cnt = 0;
	while (head != NULL) {
		cnt++;
		head = head->base.next;
	}
	if (cnt != 1) {
		comperror("'copy' only takes 1 parameter");
		return NULL;
	}

	struct symbol* copy = Symbol("__copy__", current_scope, SYMBOL_FUNC, Declare(0, "fn", 1));
	struct param* dest = Param("int", "__copy_dest__", 0, 0, 1);
	struct param* src = Param("int", "__copy_src__", 0, 0, 1);
	struct param* size = Param("int", "__copy_size__", 0, 0, 1);
	dest->base.next = src;
	src->base.next = size;
	size->base.next = NULL;

	copy = sym_make_func(copy, dest);
	param_list_free(dest);

	/* if (type_check_call_args(al, copy) != 0) { */
	/* 	comperror("'copy' not required for int, real or byte"); */
	/* 	call_free(Call(al, copy)); */
	/* 	return NULL; */
	/* } */
	ht_add(sym_table, (struct entry*)copy);
	return Call(al, copy);
}

static int store_regs(void)
{
	char* type = "int";
	int curr = get_curr_reg(type);

	// rdi
	if (curr >= 0) {
  		struct tac* store = Tac();
		store->op = strdup("=");
		tac_printf(&store->l, "_store_%d", 0);
		tac_printf(&store->r, "%s_%%tr%d", type, 0);
		struct symbol* store_sym = Symbol(store->l, current_scope, SYMBOL_VAR,
						  Declare(0, type, 1));
		stack_add_symbol(store_sym);
		ht_add(sym_table, (struct entry*)store_sym);
		tac_add(store);
	}
	// rsi
	if (curr >= 1) {
  		struct tac* store = Tac();
		store->op = strdup("=");
		tac_printf(&store->l, "_store_%d", 1);
		tac_printf(&store->r, "%s_%%tr%d", type, 1);
		struct symbol* store_sym = Symbol(store->l, current_scope, SYMBOL_VAR,
						  Declare(0, type, 1));
		stack_add_symbol(store_sym);
		ht_add(sym_table, (struct entry*)store_sym);
		tac_add(store);
	}
	// rcx
	if (curr >= 3) {
  		struct tac* store = Tac();
		store->op = strdup("=");
		tac_printf(&store->l, "_store_%d", 3);
		tac_printf(&store->r, "%s_%%tr%d", type, 3);
		struct symbol* store_sym = Symbol(store->l, current_scope, SYMBOL_VAR,
						  Declare(0, type, 1));
		stack_add_symbol(store_sym);
		ht_add(sym_table, (struct entry*)store_sym);
		tac_add(store);
	}

	return curr;
}

static void restore_regs(int regs)
{
	int curr = regs;
	char* type = "int";

	// rdi
	if (curr >= 0) {
		struct tac* restore = Tac();
		restore->op = strdup("=");
		tac_printf(&restore->l, "%s_%%tr%d", type, 0);
		tac_printf(&restore->r, "_store_%d", 0);
		tac_add(restore);
	}
	// rsi
	if (curr >= 1) {
		struct tac* restore = Tac();
		restore->op = strdup("=");
		tac_printf(&restore->l, "%s_%%tr%d", type, 1);
		tac_printf(&restore->r, "_store_%d", 1);
		tac_add(restore);
	}
	// rcx
	if (curr >= 3) {
		struct tac* restore = Tac();
		restore->op = strdup("=");
		tac_printf(&restore->l, "%s_%%tr%d", type, 3);
		tac_printf(&restore->r, "_store_%d", 3);
		tac_add(restore);
	}

	return;
}

void copy_add_tac(struct call* c, struct id_list* ids)
{
	int to_restore = store_regs();
	struct id_list* dests = ids;

	free(c->ret_type);
	c->ret_type = strdup(sym_get_type(dests->id));

	while (dests) {
		struct tac* cdf = Tac();
		cdf->op = strdup("cdf");
		cdf->l = strdup("");
		cdf->r = strdup("");
		tac_add(cdf);
		// movq $num_of, %rcx
		struct tac* num_of = Tac();
		num_of->op = strdup("=");
		num_of->l = strdup("int_%%tr3");
		tac_printf(&num_of->r, "$%d", dests->id->declare->num_of);
		tac_add(num_of);
		// leaq src(%rbp), %rsi
		struct tac* src = Tac();
	        src->op = strdup("=&");
		src->l = strdup("int_%%tr1");
		src->r = strdup(c->args->u.id.sym->entry.name);
		tac_add(src);
		// leaq dest(%rbp), %rdi
		struct tac* dest = Tac();
	        dest->op = strdup("=&");
		dest->l = strdup("int_%%tr0");
		dest->r = strdup(dests->id->entry.name);
		tac_add(dest);
		// rep movs(type)
		struct tac* rep = Tac();
		rep->op = strdup("rep");
		rep->l = strdup("movs");
		rep->r = strdup(sym_get_type(dests->id));
		tac_add(rep);
		dests = dests->next;
	}

	restore_regs(to_restore);

	return;
}
