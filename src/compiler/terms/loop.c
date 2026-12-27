#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "loop.h"

#include "tac.h"
#include "hash_table.h"


struct loop* Loop(struct cond* c)
{

	switch (c->type) {
        case COND_RVALUE_EXP:
        case COND_RVALUE_AND:
        case COND_RVALUE_OR:
		fprintf(stderr, "Can only loop cond rval COMP\n");
		return NULL;
        case COND_RVALUE_COMP:
		break;
        default:
		fprintf(stderr, "Unknown cond rval type\n");
		return NULL;
	}

	struct loop* l = (struct loop*)malloc(sizeof(struct loop));
	l->cond = c;
	return l;
}

void loop_free(struct loop* l)
{
	cond_free(l->cond);
	free(l);
	return;
}

int loop_start_add_tac(void)
{
	static int loop_counter = 0;
	struct tac* t = Tac();

	t->op = strdup("L");
	t->r = strdup("");
	tac_printf(&t->l, "Lloop_%d:", loop_counter);
	tac_add(t);

	return loop_counter++;
}

/*
 * .Lloop:
 *     cmp
 *     je .Lfalse
 *     <scope>
 *     jmp .Lloop
 * .Lfalse:
 *     ...
 */
void loop_add_tac(struct loop* l, int n)
{
	struct tac* t = Tac();

	t->op = strdup("jmp");
	t->r = strdup("");
	tac_printf(&t->l, "Lloop_%d", n);
	tac_add(t);

	cond_add_tac(l->cond);
	return;
}
