#include "or.h"

#include "string.h"
#include "stdio.h"
#include "stdlib.h"

#include "tac.h"

struct or* Or(void)
{
	struct or* o = (struct or*)malloc(sizeof(struct or));

	struct tac* cmp = Tac();
	cmp->op = strdup("[==]");
	tac_printf(&cmp->r, "%s", get_err_reg());

	tac_printf(&cmp->l, "int_%%tr%d", 0);
	cmp->next = NULL;
	o->cmp = cmp;

	struct tac* l_false = Tac();
	l_false->op = strdup("[je]");
	tac_printf(&l_false->l,  "Lfalse_%d", label_counter);

	l_false->r = strdup("");
	l_false->next = NULL;
	o->l_false = l_false;

	return o;
}

void or_add_tac(struct or* o)
{


	tac_add(o->cmp);
	tac_add(o->l_false);

	return;
}

void or_free(struct or* o)
{
	tac_free(o->cmp);
	tac_free(o->l_false);
	free(o);
	return;

}
