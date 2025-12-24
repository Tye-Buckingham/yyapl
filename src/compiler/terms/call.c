#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "call.h"
#include "symbol.h"
#include "prototype.h"
#include "declare.h"
#include "id_list.h"
#include "arg_list.h"
#include "type_list.h"
#include "param_list.h"
#include "array_index.h"
#include "param.h"
#include "arg.h"
#include "exp.h"
#include "copy.h"

#include "hash_table.h"
#include "tac.h"

#include "exit.h"
#include "real2int.h"

extern struct hash_table* sym_table;

struct call* Call(struct arg* args, struct symbol* name)
{
	struct call* c = (struct call*)malloc(sizeof(struct call));
	c->name = name;
	c->args = args;
	// sym can go out of scope before checking ret type
	switch (name->type) {
	case SYMBOL_FUNC:
		c->ret_type = strdup(name->declare->type);
		break;
	case SYMBOL_VAR:
		c->ret_type = strdup(name->prototype->ret_type);
		break;
	}
	return c;
}

char* call_get_type(struct call* c)
{
	return c->ret_type;
}

int* call_get_copy_list(struct call* c)
{
	return c->name->prototype->copies;
}

static int call_store_regs(char* type)
{
	int curr = get_curr_reg(type);
	for (int i = 0; i < curr; i++) {
   		struct tac* store = Tac();
		store->op = strdup("=");
		tac_printf(&store->l, "_store_%d", i);
		tac_printf(&store->r, "%s_%%tr%d", type, i);
		struct symbol* store_sym = Symbol(store->l, current_scope, SYMBOL_VAR,
						  Declare(0, type, 1));
		stack_add_symbol(store_sym);
		ht_add(sym_table, (struct entry*)store_sym);
		tac_add(store);
	}

	return curr;
}

static void call_restore_regs(int regs, char* type)
{
	int curr = regs;
	for (int i = 0; i < curr; i++) {
		struct tac* restore = Tac();
		restore->op = strdup("=");
		tac_printf(&restore->l, "%s_%%tr%d", type, i);
		tac_printf(&restore->r, "_store_%d", i);
		tac_add(restore);
	}

	return;
}

static int call_reg(char* c)
{
	if (strncmp(c, "fn_", strlen("fn_")) == 0) {
		return atoi(&c[strlen("fn_%xr")]);
	}
	return -1;
}

static struct param* call_get_param_list(struct call* c)
{
	return c->name->params;
}

void call_add_tac(struct call* c)
{
	if (strcmp(c->name->entry.name, "__exit__") == 0) {
		return exit_add_tac(c);
	}
	else if (strcmp(c->name->entry.name, "__real2int__") == 0) {
		return real2int_add_tac(c);
	}
	else if (strcmp(c->name->entry.name, "__copy__") == 0) {
		exit(1);
	}

	struct tac* tac = Tac();
	struct tac* args_tac;
	struct arg* args = c->args;
	struct param* params = c->name->params;
	int exp_cnt = 0;

	int reg_cnt = call_store_regs("int");
	int reg_fp_cnt = call_store_regs("real");

	struct tac* allocs = NULL;

	while (args != NULL) {
		char* type = NULL;
		char* name = NULL;
		args_tac = Tac();
		args_tac->op = strdup("=");

		switch (args->kind) {
		case ARG_CALL:
			call_add_tac(args->u.call);
			type = call_get_type(args->u.call);
			tac_printf(&args_tac->l, "%s_%%pr%d", type, get_reg(type));
			tac_printf(&args_tac->r, "%s_%%tr%d", type, get_ret_reg());
			break;
		case ARG_EXP:
			exp_add_tac(args->u.exp, exp_cnt);
			type = exp_get_type(args->u.exp);
			tac_printf(&args_tac->l, "%s_%%pr%d", type, get_reg(type));
			tac_printf(&args_tac->r, "%s_%%tr%d", exp_get_type(args->u.exp), exp_cnt++);
			break;
		case ARG_ID:
			type = sym_get_type(args->u.id.sym);
			name = strdup(args->u.id.sym->entry.name);
			// TODO
			if (params && params->copy) {
				struct tac* store = Tac();
				store->op = strdup("map");
				tac_printf(&store->l, "_copy_%d", exp_cnt);
				tac_printf(&store->r, "%s_%%pr%d", params->base.type, exp_cnt);
				struct symbol* store_sym = Symbol(store->l, current_scope, SYMBOL_VAR,
								  Declare(0, params->base.type, params->num_of));
				free(name);
				name = strdup(store->l);
				stack_add_symbol(store_sym);
				ht_add(sym_table, (struct entry*)store_sym);
				tac_free(store);

				struct id_list* node = (struct id_list*)malloc(sizeof(struct id_list));
				node->id = store_sym;
				node->id_offset = args->u.id.offset;
				node->next = NULL;
				copy_add_tac(c, node);
				id_list_free(node);

			}
			if (args->u.id.offset->type == AI_INT &&
			    args->u.id.offset->u.num == 0) {
				args_tac->r = strdup(name);
				if (sym_pass_as_pointer(args->u.id.sym)) {
					free(args_tac->op);
					args_tac->op = strdup("=&");
					tac_printf(&args_tac->l, "%s_%%pr%d", "int", exp_cnt++);
				} else {
					tac_printf(&args_tac->l, "%s_%%pr%d", type, exp_cnt++);
				}

			}
			else if (args->u.id.offset->type == AI_EXP) {
				tac_printf(&args_tac->l, "%s_%%pr%d", type, exp_cnt++);
				tac_printf(&tac->r, "%s+%s%s",
					   name,
					   args->u.id.offset->u.reg,
					   sym_get_type(args->u.id.sym));
			}
			else
			{
				tac_printf(&args_tac->l, "%s_%%pr%d", type, exp_cnt++);
				tac_printf(&tac->r, "%s+%d%s",
					   name,
					   args->u.id.offset->u.num,
					   sym_get_type(args->u.id.sym));
			}
			free(name);
			break;
		}

		tac_add(args_tac);
		args = args->base.next;
		// TODO
		if (params) {
			params = params->base.next;
		}
	}

	tac->r = strdup("(null)");
	tac->l = strdup(c->name->entry.name);

	switch (c->name->type) {
	case SYMBOL_FUNC:
		tac->op = strdup("call");
		break;
	case SYMBOL_VAR:
		tac->op = strdup("calli");
		break;
	}

	tac_add(tac);

	// TODO: hack, should make new tac
	int c_reg = -1;
	if ((c_reg = call_reg(tac->l)) != -1) {
		if (c_reg <= reg_cnt) {
			tac_printf(&tac->l, "_store_%d", c_reg);
			tac_remove_last();
			tac_add(tac);
		}
	}

	call_restore_regs(reg_cnt, "int");
	call_restore_regs(reg_fp_cnt, "real");

	return;
}

void call_free(struct call* c)
{
	arg_list_free(c->args);
	/* if (strncmp(c->name->entry.name, "__", 2) == 0) { */
	/* 	sym_free(c->name); */
	/* } */
	free(c->ret_type);
	free(c);
	return;
}
