
#include "tac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "symbol.h"
#include "record.h"
#include "func.h"
#include "declare.h"
#include "declare_list.h"
#include "mem_manager.h"
#include "hash_table.h"


/*
  exp, inner_exp, assign, ret, call, param_list, func, cond

  scope, declare < mem related
 */

#define RR 731
#define ER 732

extern int is_interface;

char* errno = "errno";

int cur_adr = 0;
int cur_reg = 0;
int cur_fp_reg = 0;

extern char** fname_stack;
extern int fname_stack_size;

static struct tac_func* tfs;

static void add_stack(struct tac_stack* ts);
static struct tac_func* get_func(void);

struct tac* Tac(void)
{
	return (struct tac*)calloc(1, sizeof(struct tac));
}

int tac_printf(char **strp, const char *fmt, ...)
{
    va_list args;
    va_list args_copy;
    int needed;

    va_start(args, fmt);
    va_copy(args_copy, args);

    needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    if (needed < 0) {
        va_end(args_copy);
        return -1;
    }

    char *new_buf = realloc(*strp, needed + 1);
    if (!new_buf) {
        va_end(args_copy);
        return -1;
    }

    *strp = new_buf;

    vsnprintf(*strp, needed + 1, fmt, args_copy);
    va_end(args_copy);

    return needed;
}

void tac_init(void)
{
	if (is_interface)
		return;

	tfs = (struct tac_func*)malloc(sizeof(struct tac_func));
	tfs->next = NULL;
	tfs->name = strdup("global");

	tfs->stack = (struct tac_stack*)malloc(sizeof(struct tac_stack));
	tfs->stack->declares = Tac();
	tfs->stack->declares->op = strdup("1");
	tfs->stack->declares->l = strdup("errno");
	tfs->stack->declares->r = strdup("byte");
	tfs->stack->declares->next = NULL;

	tfs->mp = NULL;
	tfs->ml = NULL;

	tfs->stms = NULL;

	return;
}

int get_exit_reg(void)
{
	return ER;
}

char* get_err_reg(void)
{
	return errno;
}

int get_ret_reg(void)
{
	return RR;
}

int get_curr_reg(char* type)
{
	if (strcmp(type, "real") == 0) {
		return cur_fp_reg;
	}
	return cur_reg;
}

int get_reg(char* type)
{
	if (strcmp(type, "real") == 0) {
		return cur_fp_reg++;
	}
	return cur_reg++;
}

void release_reg(char* type)
{
	if (strcmp(type, "real") == 0) {
		if (--cur_fp_reg < 0) {
			perror("NEGATIVE GEN REG");
			cur_fp_reg = 0;
			return;
		}
	}
	if (--cur_reg < 0) {
		perror("NEGATIVE GEN REG");
		cur_reg = 0;
	}

	return;
}

void release_regs(void)
{
	cur_reg = 0;
	cur_fp_reg = 0;
	return;
}

static void handle_sym_mem_loc(struct tac* t)
{
	struct tac_func* tf = tfs;
	struct tac_func* top_func = get_func();
	char* local = NULL;
	char* global = NULL;
	// symbol names prepend with funcname_*
	global = mm_get_mapped_mem(tf->mp, t->l);
	local = mm_get_mapped_mem(top_func->mp, t->l);

	// calls shouldn't be re-mapped
	if ((strcmp(t->op, "cdf") != 0 || strcmp(t->op, "call") != 0)
	    && strcmp(local, t->l) != 0) {
		free(t->l);
		t->l = strdup(local);
	}
	else if ((strcmp(t->op, "cdf") != 0 || strcmp(t->op, "call") != 0)
	    && strcmp(global, t->l) != 0) {
		free(t->l);
		t->l = strdup(global);
	}
	free(local);
	free(global);

	local = mm_get_mapped_mem(tf->mp, t->r);
	global = mm_get_mapped_mem(top_func->mp, t->r);

	// r-operand is symbol
	if ((strcmp(t->op, "call") != 0) && (strcmp(local, t->r) != 0)) {
		free(t->r);
		t->r = strdup(local);
	}
	else if ((strcmp(t->op, "call") != 0) && (strcmp(global, t->r) != 0)) {
		free(t->r);
		t->r = strdup(global);
	}
	free(local);
	free(global);

	return;
}

void tac_remove_last(void)
{
	if (is_interface)
		return;

	struct tac_func* top_func = get_func();
	struct tac* head = top_func->stms;
	struct tac* prev = NULL;

	if (!head) {
		return;
	}

	while (head->next) {
		prev = head;
		head = head->next;
	}

	// TODO: should free here

	if (prev) {
		prev->next = NULL;
	} else {
		top_func->stms = NULL;
	}

	return;
}

void tac_add(struct tac* t)
{
	if (is_interface)
		return;

	struct tac_func* top_func = get_func();
	struct tac* head = top_func->stms;

	// map arg reg to symbol name
	if (strcmp(t->op, "map") == 0) {
		top_func->mp = mm_add_mem_map(top_func->mp, t->l, t->r);
		return;
	}

	// convert sym name and get mem loc
	handle_sym_mem_loc(t);

	t->next = NULL;

	if (!top_func->stms) {
		top_func->stms = t;
		return;
	}

	while (head->next) {
		head = head->next;
	}

	if (head == t) {
		perror("LOOP!\n");
		exit(1);
	}

	head->next = t;
	return;
}

void tac_free(struct tac* t)
{
	if (is_interface)
		return;

	free(t->l);
	free(t->r);
	free(t->op);
	free(t);
	return;
}

static struct tac_func* get_func(void)
{
	struct tac_func* head = tfs;
	while (head->next) {
		head = head->next;
	}
	return head;
}

struct tac_func* tac_get_top_func(void)
{
	return tfs;
}

void spill_free(struct spill* s)
{
	if (!s) {
		return;
	}
	spill_free(s->next);
	free(s->spill);
	free(s);
	return;
}

void stack_append_spill(struct tac_func* tf, struct spill* s, const char* sp)
{

	if (is_interface)
		return;

	struct tac* t;
	struct tac* tac = Tac();

	tac_printf(&tac->l, "%s_%s", tf->name, s->spill);
	// add to stack if not already there

	tf->mp = mm_add_mem_map(tf->mp, s->spill, tac->l);
	tac_printf(&s->spill, "%s%s", tac->l, sp);

	tac->op = strdup("1");
	tac->r = strdup("int");

	tac->next = NULL;
	t = tf->stack->declares;
	while (t->next) {
		if (strcmp(tac->l, t->l) == 0) {
			tac_free(tac);
			return;
		}
		t = t->next;
	}
	if (strcmp(tac->l, t->l) == 0) {
		tac_free(tac);
		return;
	}
	t->next = tac;

	return;
}

void stack_prepend_spill(struct tac_func* tf, struct spill* s, const char* sp)
{

	if (is_interface)
		return;

	struct tac* t;
	struct tac* tac = Tac();

	tac_printf(&tac->l, "%s_%s", tf->name, s->spill);
	// add to stack if not already there

	tf->mp = mm_add_mem_map(tf->mp, s->spill, tac->l);
	tac_printf(&s->spill, "%s%s", tac->l, sp);

	tac->op = strdup("-1");
	tac->r = strdup("int");

	tac->next = NULL;
	t = tf->stack->declares;
	while (t->next) {
		if (strcmp(tac->l, t->l) == 0) {
			tac_free(tac);
			return;
		}
		t = t->next;
	}
	if (strcmp(tac->l, t->l) == 0) {
		tac_free(tac);
		return;
	}
	t->next = tac;

	return;
}

static int is_in_stack(struct tac_stack* ts, struct tac* t)
{
	struct tac* head = ts->declares;
	while (head) {
		if (strcmp(t->l, head->l) == 0) {
			return 1;
		}
		head = head->next;
	}
	return 0;
}

void stack_insert_record(struct tac_func* tf, struct record* r, struct symbol* id)
{
	struct tac* t;

	struct declare_list* dl = r->elements;
	struct tac* tac = Tac();

	// add record address at 0 offset to members
	tac_printf(&tac->op, "%d", 0);
	tac_printf(&tac->r, "%s", "");
	switch (id->type) {
	case SYMBOL_VAR:
		if (id->entry.scope == 0) {
			tac_printf(&tac->l, "%s_%s_%s", fname_stack[fname_stack_size-1], id->entry.name, r->entry.name);
		}
		else {
			tac_printf(&tac->l, "%s_%s_%s", tf->name, id->entry.name, r->entry.name);
		}
		break;
	case SYMBOL_FUNC:
		break;
	}

	if (is_in_stack(tf->stack, tac)) {
		tac_free(tac);
		return;
	}

	tf->mp = mm_add_mem_map(tf->mp, id->entry.name, tac->l);

	if (is_interface && id->entry.scope > 0) {
		tac_free(tac);
	}
	else {

		if (!tf->stack->declares) {
			tf->stack->declares = tac;
			tf->stack->declares->next = NULL;
		} else if (id->declare) {
			tac->next = tf->stack->declares;
			tf->stack->declares = tac;
		} else {
			tac->next = NULL;
			t = tf->stack->declares;
			while (t->next) t = t->next;
			t->next = tac;
		}
	}


	while (dl) {
		tac = Tac();
		struct symbol* s = dl->declare;

		tac_printf(&tac->op, "%d", s->declare->num_of);

		tac_printf(&tac->r, "%s", s->declare->type);

		switch (s->type) {
		case SYMBOL_VAR:
			if (id->entry.scope == 0) {
				tac_printf(&tac->l, "%s_%s_%s_%s", fname_stack[fname_stack_size-1], id->entry.name, r->entry.name, s->entry.name);
			}
			else {
				tac_printf(&tac->l, "%s_%s_%s_%s", tf->name, id->entry.name, r->entry.name, s->entry.name);
			}
			break;
		case SYMBOL_FUNC:
			break;
		}

		if (is_in_stack(tf->stack, tac)) {
			tac_free(tac);
			return;
		}

		tf->mp = mm_add_mem_map(tf->mp, s->entry.name, tac->l);

		if (is_interface && id->entry.scope > 0) {
			tac_free(tac);
			dl = dl->next;
			continue;
		}

		if (!tf->stack->declares) {
			tf->stack->declares = tac;
			tf->stack->declares->next = NULL;
		} else if (s->declare) {
			tac->next = tf->stack->declares;
			tf->stack->declares = tac;
		} else {
			tac->next = NULL;
			t = tf->stack->declares;
			while (t->next) t = t->next;
			t->next = tac;
		}
		dl = dl->next;
	}

	return;
}

void stack_init_symbol(struct symbol* s, uint64_t value)
{
	struct tac* init = Tac();
	init->op = strdup("=");
	init->l = strdup(s->entry.name);
	init->r = strdup("$0");
	tac_add(init);
	return;
}

void stack_insert_symbol(struct tac_func* tf, struct symbol* s)
{

	struct tac* t;
	struct tac* tac = Tac();

	tac_printf(&tac->op, "%d", s->declare->num_of);

	tac_printf(&tac->r, "%s", s->declare->type);

	switch (s->type) {
	case SYMBOL_VAR:
		if (s->entry.scope == 0 && !strstr(s->entry.name, "_double")) {
			tac_printf(&tac->l, "%s_%s", fname_stack[fname_stack_size-1], s->entry.name);
		}
		else if (strstr(s->entry.name, "_double")) {
			tac_printf(&tac->l, "%s", s->entry.name);
		}
		else {
			tac_printf(&tac->l, "%s_%s", tf->name, s->entry.name);
		}
		break;
	case SYMBOL_FUNC:
		break;
	}

	if (is_in_stack(tf->stack, tac)) {
		tac_free(tac);
		return;
	}

	tf->mp = mm_add_mem_map(tf->mp, s->entry.name, tac->l);

	if (is_interface && s->entry.scope > 0) {
		tac_free(tac);
		return;
	}

	if (!tf->stack->declares) {
		tf->stack->declares = tac;
		tf->stack->declares->next = NULL;
	} else if (s->declare) {
		tac->next = tf->stack->declares;
		tf->stack->declares = tac;
	} else {
		tac->next = NULL;
		t = tf->stack->declares;
		while (t->next) t = t->next;
		t->next = tac;
	}

	return;
}

void stack_add_symbol(struct symbol* s)
{
	struct tac_func* top_func = get_func();
	stack_insert_symbol(top_func, s);
	return;
}

void stack_add_record(struct record* r, struct symbol* id)
{
	struct tac_func* top_func = get_func();
	stack_insert_record(top_func, r, id);
	return;
}

void static_add_symbol(struct symbol* s)
{
	struct tac_func* global_scope = tfs;
	stack_insert_symbol(global_scope, s);
	return;
}

void stack_remove_symbol(struct symbol* s)
{
	struct tac_func* top_func = get_func();
	struct tac* temp = top_func->stack->declares;

	if (!temp) {
		return;
	}

	struct tac* prev = NULL;

	char* map_name = mm_get_mapped_mem(top_func->mp, s->entry.name);

	if (strcmp(temp->l, map_name) == 0) {
		top_func->stack->declares = temp->next;
		free(temp->l);
		free(temp->r);
		free(temp->op);
		free(temp);
		top_func->mp = mm_remove_mem_map(top_func->mp, s->entry.name);
		free(map_name);
		return;
	}

	while ((temp) && (strcmp(temp->l, map_name) != 0)) {
		prev = temp;
		temp = temp->next;
	}

	free(map_name);

	if (!temp) {
		return;
	}

	prev->next = temp->next;
	free(temp->l);
	free(temp->r);
	free(temp->op);
	free(temp);
	top_func->mp = mm_remove_mem_map(top_func->mp, s->entry.name);
	return;
}

static void add_func(struct tac_func* tf)
{
	struct tac_func* head = get_func();
	tf->next = NULL;
	head->next = tf;
	return;
}

void tac_add_func(struct symbol* f)
{
	if (is_interface)
		return;

	struct tac_func* tf = (struct tac_func*)malloc(sizeof(struct tac_func));
	tf->name = strdup(f->entry.name);
	tf->next = NULL;

	struct tac_stack* ts = (struct tac_stack*)malloc(sizeof(struct tac_stack));
	tf->stack = ts;
	tf->stack->declares = NULL;

	tf->mp = NULL;
	tf->ml = NULL;

	add_func(tf);
	add_stack(ts);

	tf->stms = NULL;

	return;
}

void tac_ret_to_prev_func(void)
{
	if (!tfs || !tfs->next) {
		return;
	}
	struct tac_func *prev_prev = NULL;
	struct tac_func *prev = tfs;
	struct tac_func *curr = tfs->next;

	while (curr->next) {
		prev_prev = prev;
		prev = curr;
		curr = curr->next;
	}

	curr->next = prev;
	prev->next = NULL;

	if (prev_prev) {
		prev_prev->next = curr;
	} else {
		tfs = curr;
	}
}

void tac_add_declare(struct tac* t)
{
	struct tac* head = tfs->stack->declares;
	while (head->next) {
		head = head->next;
	}
	head->next = t;
	t->next = NULL;
	return;
}

static void add_stack(struct tac_stack* ts)
{
	if (is_interface)
		return;

	struct tac_func* tail = get_func();
	tail->stack = ts;
	return;
}

void tac_add_scope(void)
{

	return;
}

static void emit_tacs(struct tac* t)
{
	if (!t)
		return;

	emit_tacs(t->next);

	free(t->op);
	free(t->l);
	free(t->r);
	free(t->next);
	return;
}

static void emit_stack(struct tac_stack* s)
{
	emit_tacs(s->declares);
	free(s->declares);
	return;
}

static void emit_func(struct tac_func* f)
{
	if (!f)
		return;

	emit_stack(f->stack);
	emit_tacs(f->stms);
	// TODO
	//mem_map_free(f->mp);
	//mem_loc_free(f->ml);
	//free(f->name);

	emit_func(f->next);

	return;
}

void tac_emit(void)
{
	emit_func(tfs);
	return;
}
