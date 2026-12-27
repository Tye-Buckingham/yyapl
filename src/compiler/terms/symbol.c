#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

#include "symbol.h"
#include "declare.h"
#include "param_list.h"
#include "param.h"
#include "type_list.h"
#include "prototype.h"
#include "hash_table.h"

#include "comp.tab.h"

extern char* fname;
extern int is_interface;

struct symbol* Symbol(const char* name, int scope, enum symbol_type type, struct declare* declare)
{
	struct symbol* s = (struct symbol*)calloc(1, sizeof(struct symbol));
	if (!s) {
		fprintf(stderr, "malloc failed\n");
		exit(1);
	}

	s->type = type;
	s->declare = declare;
	Entry(&s->entry, name, scope);
	s->lineno = complineno;
	s->col = compcolumn - strlen(name);
	s->prototype = NULL;
	return s;
}

int sym_pass_as_pointer(struct symbol* s)
{
	return s->declare->num_of > 1;
}

struct symbol* symbol_cpy(struct symbol* src)
{
	struct symbol* cp = (struct symbol*)malloc(sizeof(struct symbol));

	cp->type = src->type;
	cp->lineno = src->lineno;
	cp->col = src->col;

	Entry(&cp->entry, src->entry.name, src->entry.scope);

	cp->declare = declare_cpy(src->declare);

	cp->prototype = prototype_cpy(src->prototype);

	return cp;
}

char* sym_get_ret_type(struct symbol* s)
{
	if (s->type == SYMBOL_FUNC) {
		return s->declare->type;
	}
	else if (strcmp(s->declare->type, "fn") == 0) {
		return s->prototype->ret_type;
	}
	else {
		fprintf(stderr, "non function symbol won't have return type\n");
		exit(1);
	}

}

struct symbol* sym_make_func(struct symbol* s, struct param* pl)
{
	s->type = SYMBOL_FUNC;
	s->params = param_list_cpy(pl);
	return s;
}

void sym_free(struct symbol* s)
{
	switch (s->type) {
	case SYMBOL_FUNC:
		param_list_free(s->params);
		break;
	case SYMBOL_VAR:
		if (strcmp(s->declare->type, "fn") == 0) {
			prototype_free(s->prototype);
		}
		break;
	}
	declare_free(s->declare);

	entry_free(&s->entry);
	free(s);
	return;
}

char* sym_get_type(struct symbol* s)
{
	switch (s->type) {
	case SYMBOL_FUNC:
		return "fn";
	case SYMBOL_VAR:
		return s->declare->type;
	}

	fprintf(stderr, "Unknown symbol type\n");
	exit(1);
}
