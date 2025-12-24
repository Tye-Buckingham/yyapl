#include "and.h"

#include "string.h"
#include "stdio.h"
#include "stdlib.h"

#include "tac.h"

struct and* And(void)
{
	struct and* a = (struct and*)malloc(sizeof(struct and));

	struct tac* cmp = Tac();

	cmp->op = strdup("[!=]");

	tac_printf(&cmp->r, "%s", get_err_reg());
	tac_printf(&cmp->l, "int_%%tr%d", 0);

	cmp->next = NULL;
	a->cmp = cmp;

	struct tac* l_false = Tac();

	l_false->op = strdup("[jne]");

	tac_printf(&l_false->l, "Lfalse_%d", label_counter);

	l_false->r = strdup("");

	l_false->next = NULL;
	a->l_false = l_false;

	return a;
}

void and_add_tac(struct and* a)
{

	tac_add(a->cmp);
	tac_add(a->l_false);

	return;
}

void and_free(struct and* a)
{
	tac_free(a->cmp);
	tac_free(a->l_false);
	free(a);
	return;
}
