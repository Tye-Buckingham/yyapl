#include <string.h>

#include "unity.h"
#include "hash_table.h"
#include "symbol.h"
#include "declare.h"
#include "entry.h"

static void hash_table_setUp(void) {}
static void hash_table_tearDown(void) {}

static void test_make_ht(void)
{
	struct hash_table* ht = HashTable(16);
	TEST_ASSERT_EQUAL(ht->size, 16);
	ht_free(ht);
}

static void test_add_to_ht(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d = Declare(1, "real", 1);
	struct symbol* s = Symbol("abc", 0, SYMBOL_VAR, d);
	ht = ht_add(ht, (struct entry*)s);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s));
	ht_free(ht);
	sym_free(s);
}

static void test_shouldnt_exist(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d = Declare(1, "real", 1);
	struct symbol* s = Symbol("abc", 0, SYMBOL_VAR, d);

	TEST_ASSERT_EQUAL(0, ht_exists(ht, (struct entry*)s));
	sym_free(s);
	ht_free(ht);
}

static void test_add_to_ht_then_del(void)
{
	struct hash_table* ht = HashTable(16);


	struct declare* d0 = Declare(1, "real", 1);
	struct symbol* s = Symbol("abc", 0, SYMBOL_VAR, d0);
	s->entry.type = ENTRY_SYMBOL;
	ht = ht_add(ht, (struct entry*)s);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s));

	struct declare* d1 = Declare(1, "real", 1);
	struct symbol* s_cp = Symbol("abc", 0, SYMBOL_VAR, d1);
	ht_del_last(ht, (struct entry*)s);
	TEST_ASSERT_EQUAL(0, ht_exists(ht, (struct entry*)s_cp));

	sym_free(s_cp);
	ht_free(ht);
}

static void test_add_two_ht_then_del_one(void)
{
	struct hash_table* ht = HashTable(16);

	struct declare* d0 = Declare(1, "real", 1);
	struct symbol* s = Symbol("abc", 0, SYMBOL_VAR, d0);
	ht = ht_add(ht, (struct entry*)s);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s));

	struct declare* d1 = Declare(1, "real", 1);
	struct symbol* s_cp = Symbol("abc", 0, SYMBOL_VAR, d1);
	s_cp->entry.type = ENTRY_SYMBOL;
	ht = ht_add(ht, (struct entry*)s_cp);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s_cp));

	ht_del_last(ht, (struct entry*)s_cp);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s));
	ht_free(ht);
	sym_free(s);

}

static void test_del_all(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);
	struct declare* d2 = Declare(1, "real", 1);
	struct declare* d3 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("abc", 0, SYMBOL_VAR, d0);
	s0->entry.type = ENTRY_SYMBOL;
	struct symbol* s1 = Symbol("abc", 0, SYMBOL_VAR, d1);
	s1->entry.type = ENTRY_SYMBOL;
	struct symbol* s2 = Symbol("abc", 0, SYMBOL_VAR, d2);
	s2->entry.type = ENTRY_SYMBOL;

	struct symbol* s3 = Symbol("abc", 0, SYMBOL_VAR, d3);

	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);
	ht = ht_add(ht, (struct entry*)s2);

	ht_del_all(ht, (struct entry*)s3);
	TEST_ASSERT_EQUAL(0, ht_exists(ht, (struct entry*)s3));
	sym_free(s3);
	ht_free(ht);
}

static void test_del_scope(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);
	struct declare* d2 = Declare(1, "real", 1);
	struct declare* d3 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	s0->entry.type = ENTRY_SYMBOL;
	struct symbol* s1 = Symbol("0", 0, SYMBOL_VAR, d1);
	struct symbol* s2 = Symbol("1", 1, SYMBOL_VAR, d2);

	struct symbol* s3 = Symbol("1", 1, SYMBOL_VAR, d3);

	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s2);

	ht_del_scope(ht, 0);
	TEST_ASSERT_EQUAL(0, ht_exists(ht, (struct entry*)s1));
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s3));
	sym_free(s3);
	sym_free(s1);
	sym_free(s2);

	ht_free(ht);
}

static void test_del_empty_scope(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);
	struct declare* d2 = Declare(1, "real", 1);
	struct declare* d3 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	struct symbol* s1 = Symbol("0", 0, SYMBOL_VAR, d1);
	struct symbol* s2 = Symbol("0", 0, SYMBOL_VAR, d2);

	struct symbol* s3 = Symbol("1", 1, SYMBOL_VAR, d3);

	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);
	ht = ht_add(ht, (struct entry*)s2);

	ht_del_scope(ht, 1);
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s1));
	TEST_ASSERT_EQUAL(0, ht_exists(ht, (struct entry*)s3));
	sym_free(s3);
	sym_free(s0);
	sym_free(s1);
	sym_free(s2);

	ht_free(ht);
}

static void test_del_empty_scope_inner_scope(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);
	struct declare* d2 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	struct symbol* s1 = Symbol("0", 1, SYMBOL_VAR, d1);
	s1->entry.type = ENTRY_SYMBOL;

	struct symbol* s2 = Symbol("0", 1, SYMBOL_VAR, d2);

	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);

	ht_del_scope(ht, 1);
	TEST_ASSERT_EQUAL(1, ht_exists_in_scope(ht, (struct entry*)s0, 0));
	TEST_ASSERT_EQUAL(0, ht_exists_in_scope(ht, (struct entry*)s2, 1));
	sym_free(s2);
	sym_free(s0);
	ht_free(ht);
}

static void test_del_empty_scope_outer_scope(void)
{
	struct hash_table* ht = HashTable(16);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);
	struct declare* d2 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	s0->entry.type = ENTRY_SYMBOL;
	struct symbol* s1 = Symbol("0", 1, SYMBOL_VAR, d1);

	struct symbol* s2 = Symbol("0", 0, SYMBOL_VAR, d2);

	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);

	ht_del_scope(ht, 0);
	TEST_ASSERT_EQUAL(0, ht_exists_in_scope(ht, (struct entry*)s2, 0));
	TEST_ASSERT_EQUAL(1, ht_exists_in_scope(ht, (struct entry*)s1, 1));

	sym_free(s2);
	sym_free(s1);

	ht_free(ht);
}

static void test_resize(void)
{
	struct hash_table* ht = HashTable(1);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	struct symbol* s1 = Symbol("1", 1, SYMBOL_VAR, d1);


	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);

	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s0));
	TEST_ASSERT_EQUAL(1, ht_exists(ht, (struct entry*)s1));
	TEST_ASSERT_EQUAL(2, ht->size);
	sym_free(s0);
	sym_free(s1);

	ht_free(ht);
}

static void test_lookup(void)
{
	struct hash_table* ht = HashTable(1024);
	struct declare* d0 = Declare(1, "real", 1);
	struct declare* d1 = Declare(1, "real", 1);

	struct symbol* s0 = Symbol("0", 0, SYMBOL_VAR, d0);
	struct symbol* s1 = Symbol("1", 1, SYMBOL_VAR, d1);


	ht = ht_add(ht, (struct entry*)s0);
	ht = ht_add(ht, (struct entry*)s1);

	TEST_ASSERT_EQUAL(s0, ht_lookup(ht, "0", 0));
	TEST_ASSERT_EQUAL(s1, ht_lookup(ht, "1", 1));
	TEST_ASSERT_EQUAL(NULL, ht_lookup(ht, "2", 1));
	TEST_ASSERT_EQUAL(NULL, ht_lookup(ht, "3", 0));

	sym_free(s0);
	sym_free(s1);

	ht_free(ht);
}

void test_hash_table(void)
{
	RUN_TEST(test_make_ht);
	RUN_TEST(test_shouldnt_exist);
	RUN_TEST(test_add_to_ht);
	RUN_TEST(test_add_to_ht_then_del);
	RUN_TEST(test_add_two_ht_then_del_one);
	RUN_TEST(test_del_all);
	RUN_TEST(test_del_scope);
	RUN_TEST(test_del_empty_scope);
	RUN_TEST(test_del_empty_scope_inner_scope);
	RUN_TEST(test_del_empty_scope_outer_scope);
	RUN_TEST(test_resize);
	RUN_TEST(test_lookup);
	return;
}
