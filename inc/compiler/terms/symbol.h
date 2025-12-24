#ifndef SYMBOL_H
#define SYMBOL_H

#include <stdint.h>

#include "entry.h"

extern int complineno;
extern int compcolumn;

struct declare;
struct param;
struct lambda;

enum symbol_type {
	SYMBOL_VAR,
	SYMBOL_FUNC
};

struct type_list;
struct prototype;

struct symbol {
	struct entry entry;
	enum symbol_type type;
	struct declare* declare;
	struct prototype* prototype;
	struct param* params;
	int lineno;
	int col;
};

struct symbol* Symbol(const char* name, int scope, enum symbol_type type, struct declare* declare);
char* sym_get_ret_type(struct symbol* s);
int sym_pass_as_pointer(struct symbol* s);
struct symbol* symbol_cpy(struct symbol* src);
struct symbol* sym_make_func(struct symbol* s, struct param* pl);
void sym_free(struct symbol* s);
char* sym_get_type(struct symbol* s);

#endif /* SYMBOL_H */
