#include <string.h>
#include <stdlib.h>

#include "unity.h"
#include "hash_table.h"
#include "type_checker.h"
#include "terms.h"
#include "tac.h"

extern struct hash_table* sym_table;

static void type_checker_setUp(void) {}
static void type_checker_tearDown(void) {}

static void test_one_byte_arg(void)
{
	struct declare* sd = Declare(0, "byte", 1);
	struct symbol* s = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct arg* al = make_arg_sym(s, 0);
	al->base.next = NULL;

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	pl->base.next = NULL;

	f = sym_make_func(f, pl);
	TEST_ASSERT_EQUAL(0, type_check_call_args(al, f));

	arg_list_free(al);
	sym_free(s);
	sym_free(f);
	param_free(pl);

	return;
}

static void test_one_byte_arg_int_param(void)
{
	struct declare* sd = Declare(0, "int", 1);
	struct symbol* s = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct arg* al = make_arg_sym(s, 0);
	al->base.next = NULL;

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	pl->base.next = NULL;

	f = sym_make_func(f, pl);
	TEST_ASSERT_EQUAL(1, type_check_call_args(al, f));

	arg_list_free(al);
	sym_free(s);
	sym_free(f);
	param_free(pl);

	return;
}

static void test_passing_into_void(void)
{
	struct declare* sd = Declare(0, "int", 1);
	struct symbol* s = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct arg* al = make_arg_sym(s, 0);
	al->base.next = NULL;

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = NULL;

	f = sym_make_func(f, pl);
	TEST_ASSERT_EQUAL(1, type_check_call_args(al, f));

	arg_list_free(al);
	sym_free(s);
	sym_free(f);

	return;
}

static void test_passing_one_too_many(void)
{
	struct declare* sd = Declare(0, "byte", 1);
	struct symbol* s = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct arg* al = make_arg_sym(s, 0);

	struct declare* sd1 = Declare(0, "byte", 1);
	struct symbol* s1 = Symbol("arg", 0, SYMBOL_VAR, sd1);
	struct arg* a1  = make_arg_sym(s1, 0);
	al = Arg_List(al, a1);

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	pl->base.next = NULL;

	f = sym_make_func(f, pl);
	TEST_ASSERT_EQUAL(1, type_check_call_args(al, f));

	arg_list_free(al);
	sym_free(s);
	sym_free(s1);
	sym_free(f);
	param_free(pl);

	return;
}

static void test_passing_one_too_few(void)
{
	struct declare* sd = Declare(0, "int", 1);
	struct symbol* s = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct arg* al = make_arg_sym(s, 0);
	al->base.next = NULL;

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	struct param* p1 = Param("byte", "param", 0, 0, 1);
	pl = Param_List(pl, p1);

	f = sym_make_func(f, pl);
	TEST_ASSERT_EQUAL(1, type_check_call_args(al, f));

	arg_list_free(al);
	sym_free(s);
	sym_free(f);
	param_list_free(pl);

	return;
}

static void test_id_ret_scope(void)
{

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* func = Symbol("arg", 0, SYMBOL_FUNC, fd);
	struct declare* sd = Declare(0, "byte", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct ret* ret = make_ret_sym(sym, 0);
	struct scope* scope = Scope(NULL, ret);

	TEST_ASSERT_EQUAL(0, type_check_scope_ret_func(func, scope));

	scope_free(scope);
	sym_free(sym);
	sym_free(func);

	return;
}

static void test_id_wrong_type_ret_scope(void)
{

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* func = Symbol("arg", 0, SYMBOL_FUNC, fd);
	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct ret* ret = make_ret_sym(sym, 0);
	struct scope* scope = Scope(NULL, ret);

	TEST_ASSERT_EQUAL(1, type_check_scope_ret_func(func, scope));

	scope_free(scope);
	sym_free(sym);
	sym_free(func);

	return;
}

static void test_assign_id_exp_one(void)
{
	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "int", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "int", 0);
	struct exp* e = Exp(ie);

	struct assign* a = Assign(il, ASSIGN_RVALUE_EXP, (void*)e);

	TEST_ASSERT_EQUAL(0, type_check_assignment(a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	assign_free(a);
	sym_free(sym);
	sym_free(exp_sym);

	return;
}

static void test_assign_id_exp_not_declared(void)
{
	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	il->id = sym;
	il->next = NULL;

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "int", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "int", 0);
	struct exp* e = Exp(ie);

	struct assign* a = Assign(il, ASSIGN_RVALUE_EXP, (void*)e);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	assign_free(a);
	sym_free(sym);
	sym_free(exp_sym);

	return;
}

static void test_assign_id_exp_wrong_type_one(void)
{

	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "byte", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "byte", 0);
	struct exp* e = Exp(ie);

	struct assign* a = Assign(il, ASSIGN_RVALUE_EXP, (void*)e);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	assign_free(a);
	sym_free(exp_sym);
	sym_free(sym);

	return;
}

static void test_assign_scope(void)
{

	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	struct declare* ret_sd = Declare(0, "int", 1);
	struct symbol* ret_sym = Symbol("arg", 0, SYMBOL_VAR, ret_sd);
	struct ret* ret = make_ret_sym(ret_sym, 0);
	struct scope* scope = Scope(NULL, ret);

	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	struct assign* a = Assign(il, ASSIGN_RVALUE_SCOPE, (void*)scope);

	TEST_ASSERT_EQUAL(0, type_check_assignment(a));

	ht_free(sym_table);
	assign_free(a);
	sym_free(ret_sym);
	sym_free(sym);

	return;
}

static void test_assign_scope_sym_not_declared(void)
{

	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	struct declare* ret_sd = Declare(0, "int", 1);
	struct symbol* ret_sym = Symbol("arg", 0, SYMBOL_VAR, ret_sd);
	struct ret* ret = make_ret_sym(ret_sym, 0);
	struct scope* scope = Scope(NULL, ret);

	il->id = sym;
	il->next = NULL;

	struct assign* a = Assign(il, ASSIGN_RVALUE_SCOPE, (void*)scope);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a));

	ht_free(sym_table);
	assign_free(a);
	sym_free(sym);
	sym_free(ret_sym);

	return;
}

static void test_assign_scope_wrong_type(void)
{

	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	struct declare* ret_sd = Declare(0, "byte", 1);
	struct symbol* ret_sym = Symbol("arg", 0, SYMBOL_VAR, ret_sd);
	struct ret* ret = make_ret_sym(ret_sym, 0);
	struct scope* scope = Scope(NULL, ret);

	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	struct assign* a = Assign(il, ASSIGN_RVALUE_SCOPE, (void*)scope);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a));

	ht_free(sym_table);
	assign_free(a);
	sym_free(ret_sym);
	sym_free(sym);

	return;
}

static void test_assign_id_list_one(void)
{

	sym_table = HashTable(1024);

	struct declare* l_sd = Declare(0, "int", 1);
	struct symbol* l_sym = Symbol("l", 0, SYMBOL_VAR, l_sd);
	struct id_list* l_il = (struct id_list*)malloc(sizeof(struct id_list));
	l_il->id = l_sym;
	l_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)l_sym);

	struct declare* r_sd = Declare(0, "int", 1);
	struct symbol* r_sym = Symbol("r", 0, SYMBOL_VAR, r_sd);
	struct id_list* r_il = (struct id_list*)malloc(sizeof(struct id_list));
	r_il->id = r_sym;
	r_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)r_sym);

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "byte", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "byte", 0);
	struct exp* e = Exp(ie);
	struct assign* e_a = Assign(r_il, ASSIGN_RVALUE_EXP, (void*)e);
	struct assign* a_a = Assign(l_il, ASSIGN_RVALUE_ASSIGN, (void*)e_a);

	TEST_ASSERT_EQUAL(0, type_check_assignment(a_a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	assign_free(a_a);
	sym_free(exp_sym);
	sym_free(r_sym);
	sym_free(l_sym);

	return;
}

static void test_assign_id_list_one_wrong_type(void)
{

	sym_table = HashTable(1024);

	struct declare* l_sd = Declare(0, "int", 1);
	struct symbol* l_sym = Symbol("l", 0, SYMBOL_VAR, l_sd);
	struct id_list* l_il = (struct id_list*)malloc(sizeof(struct id_list));
	l_il->id = l_sym;
	l_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)l_sym);

	struct declare* r_sd = Declare(0, "byte", 1);
	struct symbol* r_sym = Symbol("r", 0, SYMBOL_VAR, r_sd);
	struct id_list* r_il = (struct id_list*)malloc(sizeof(struct id_list));
	r_il->id = r_sym;
	r_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)r_sym);

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "byte", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "byte", 0);
	struct exp* e = Exp(ie);
	struct assign* e_a = Assign(r_il, ASSIGN_RVALUE_EXP, (void*)e);
	struct assign* a_a = Assign(l_il, ASSIGN_RVALUE_ASSIGN, (void*)e_a);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a_a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	assign_free(a_a);
	sym_free(exp_sym);
	sym_free(r_sym);
	sym_free(l_sym);

	return;
}

static void test_assign_id_list_one_l_not_defined(void)
{

	sym_table = HashTable(1024);

	struct declare* l_sd = Declare(0, "int", 1);
	struct symbol* l_sym = Symbol("l", 0, SYMBOL_VAR, l_sd);
	struct id_list* l_il = (struct id_list*)malloc(sizeof(struct id_list));
	l_il->id = l_sym;
	l_il->next = NULL;

	struct declare* r_sd = Declare(0, "byte", 1);
	struct symbol* r_sym = Symbol("r", 0, SYMBOL_VAR, r_sd);
	struct id_list* r_il = (struct id_list*)malloc(sizeof(struct id_list));
	r_il->id = r_sym;
	r_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)r_sym);

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "byte", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "byte", 0);
	struct exp* e = Exp(ie);
	struct assign* e_a = Assign(r_il, ASSIGN_RVALUE_EXP, (void*)e);
	struct assign* a_a = Assign(l_il, ASSIGN_RVALUE_ASSIGN, (void*)e_a);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a_a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	sym_free(l_sym);
	sym_free(r_sym);
	sym_free(exp_sym);
	assign_free(a_a);

	return;
}

static void test_assign_id_list_one_r_not_defined(void)
{

	sym_table = HashTable(1024);

	struct declare* l_sd = Declare(0, "int", 1);
	struct symbol* l_sym = Symbol("l", 0, SYMBOL_VAR, l_sd);
	struct id_list* l_il = (struct id_list*)malloc(sizeof(struct id_list));
	l_il->id = l_sym;
	l_il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)l_sym);

	struct declare* r_sd = Declare(0, "byte", 1);
	struct symbol* r_sym = Symbol("r", 0, SYMBOL_VAR, r_sd);
	struct id_list* r_il = (struct id_list*)malloc(sizeof(struct id_list));
	r_il->id = r_sym;
	r_il->next = NULL;

	struct symbol* exp_sym = Symbol("e", 0, SYMBOL_VAR, Declare(0, "byte", 1));
	struct inner_exp* ie = make_id_exp(exp_sym, "byte", 0);
	struct exp* e = Exp(ie);
	struct assign* e_a = Assign(r_il, ASSIGN_RVALUE_EXP, (void*)e);
	struct assign* a_a = Assign(l_il, ASSIGN_RVALUE_ASSIGN, (void*)e_a);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a_a));

	ht_free(sym_table);
	tac_free(e->cmp);
	tac_free(e->l_false);
	sym_free(r_sym);
	sym_free(l_sym);
	sym_free(exp_sym);
	assign_free(a_a);

	return;
}

static void test_assign_call(void)
{
	sym_table = HashTable(1024);

	// l assignment
	struct declare* sd = Declare(0, "int", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	// function declare
	struct declare* fd = Declare(0, "int", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	pl->base.next = NULL;
	f = sym_make_func(f, pl);
	sym_table = ht_add(sym_table, (struct entry*)f);

	// call with arg list
	struct declare* cd = Declare(0, "int", 1);
	struct symbol* c = Symbol("call", 0, SYMBOL_FUNC, cd);

	// arg list for call
	struct declare* ad = Declare(0, "int", 1);
	struct symbol* ac = Symbol("call", 0, SYMBOL_FUNC, ad);
	struct arg* al = make_arg_sym(ac, 0);
	al->base.next = NULL;

	struct call* call = Call(al, c);

	struct assign* a = Assign(il, ASSIGN_RVALUE_CALL, (void*)call);

	TEST_ASSERT_EQUAL(0, type_check_assignment(a));

	ht_free(sym_table);
	assign_free(a);
	sym_free(f);
	sym_free(c);
	sym_free(ac);
	sym_free(sym);
	param_free(pl);

	return;
}

static void test_assign_call_wrong_type(void)
{
	sym_table = HashTable(1024);

	struct declare* sd = Declare(0, "real", 1);
	struct symbol* sym = Symbol("arg", 0, SYMBOL_VAR, sd);
	struct id_list* il = (struct id_list*)malloc(sizeof(struct id_list));
	il->id = sym;
	il->next = NULL;
	sym_table = ht_add(sym_table, (struct entry*)sym);

	struct declare* fd = Declare(0, "byte", 1);
	struct symbol* f = Symbol("call", 0, SYMBOL_FUNC, fd);
	struct param* pl = Param("byte", "param", 0, 0, 1);
	pl->base.next = NULL;
	f = sym_make_func(f, pl);

	sym_table = ht_add(sym_table, (struct entry*)f);

	struct declare* cd = Declare(0, "int", 1);
	struct symbol* c = Symbol("arg", 0, SYMBOL_FUNC, cd);
	struct arg* al = make_arg_sym(c, 0);
	al->base.next = NULL;

	struct call* call = Call(al, c);

	struct assign* a = Assign(il, ASSIGN_RVALUE_CALL, (void*)call);

	TEST_ASSERT_EQUAL(1, type_check_assignment(a));

	ht_free(sym_table);
	assign_free(a);
	sym_free(c);
	sym_free(f);
	sym_free(sym);
	param_free(pl);

	return;
}

void test_type_checker(void)
{
	RUN_TEST(test_one_byte_arg);
	RUN_TEST(test_one_byte_arg_int_param);
	RUN_TEST(test_passing_into_void);
	RUN_TEST(test_passing_one_too_many);
	RUN_TEST(test_passing_one_too_few);
	RUN_TEST(test_id_wrong_type_ret_scope);
	RUN_TEST(test_id_ret_scope);
	RUN_TEST(test_assign_id_exp_one);
	RUN_TEST(test_assign_id_exp_wrong_type_one);
	RUN_TEST(test_assign_scope);
	RUN_TEST(test_assign_scope_wrong_type);
	RUN_TEST(test_assign_scope_sym_not_declared);
	RUN_TEST(test_assign_id_exp_not_declared);
	RUN_TEST(test_assign_id_list_one);
	RUN_TEST(test_assign_id_list_one_wrong_type);
	RUN_TEST(test_assign_id_list_one_r_not_defined);
	RUN_TEST(test_assign_id_list_one_l_not_defined);
	RUN_TEST(test_assign_call);
	RUN_TEST(test_assign_call_wrong_type);
}
