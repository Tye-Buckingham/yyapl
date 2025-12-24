#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "declare.h"
#include "assign.h"
#include "id_list.h"
#include "symbol.h"
#include "errormsg.h"
#include "hash_table.h"
#include "tac.h"

extern int compcharpos;
extern int complineno;

struct declare* Declare(int shared, char* type, int num_of)
{
	struct declare* d = (struct declare*)malloc(sizeof(struct declare));
	d->shared = shared;
	d->type = strdup(type);
	d->num_of = num_of;
	return d;
}

struct declare* declare_cpy(struct declare* src)
{
	struct declare* cp = (struct declare*)malloc(sizeof(struct declare));

	cp->shared = src->shared;
	cp->type = strdup(src->type);
	cp->num_of = src->num_of;
	return cp;
}

uint8_t validate_declare(struct declare* d, struct assign* a, struct hash_table* sym_table, int current_scope)
{
	char err[256];

	struct id_list* id_list = a->id_list;
	struct symbol* sym;
	while (id_list != NULL) {

		if ((sym = (struct symbol*)ht_lookup(sym_table, id_list->id->entry.name, current_scope))) {
			snprintf(
				err,
				sizeof(err),
				"Error: re-definition of variable %s\nPreviously declared on line %d: ",
				id_list->id->entry.name,
				sym->lineno);
			EM_error(id_list->id->col, strlen(id_list->id->entry.name), compcharpos, complineno, err);
			// EM_print_line(sym->lineno-1);
			return 1;
		}
		sym_table = ht_add(sym_table, (struct entry*)Symbol(id_list->id->entry.name, current_scope, SYMBOL_VAR, d));
		id_list = id_list->next;
	}
	return 0;

}

void declare_free(struct declare* d)
{
	free(d->type);
	free(d);
	return;
}

void func_declare_add_tac(struct symbol* s)
{
	struct tac* tac = Tac();
	tac->r = strdup("(null)");
	tac->l = strdup(s->entry.name);
	tac->op = strdup("label");
	tac_add(tac);
	return;
}
