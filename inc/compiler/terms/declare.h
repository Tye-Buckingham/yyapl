#ifndef DECLARE_H
#define DECLARE_H

#include <stdint.h>

struct assign;
struct hash_table;
struct symbol;

struct declare {
	int shared;
	char* type;
	int num_of;
};

struct declare* Declare(int shared, char* type, int num_of);
struct declare* declare_cpy(struct declare* src);
uint8_t validate_declare(struct declare* d, struct assign* a, struct hash_table* sym_table, int current_scope);
void declare_free(struct declare* d);
void func_declare_add_tac(struct symbol* s);

#endif /* DECLARE_H */
