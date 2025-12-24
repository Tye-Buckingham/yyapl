#include "comp.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "exp.h"
#include "inner_exp.h"
#include "tac.h"

extern void comperror(char* s);

struct comp* Comp(enum comp_kind op, struct exp* l, struct exp* r)
{
	char err[256];
	struct comp* c = (struct comp*)malloc(sizeof(struct comp));
	c->kind = op;

	if (strcmp(l->inner->type, r->inner->type) != 0) {
		snprintf(
			err,
			sizeof(err),
			"Error: cannot compare with %s and %s",
			l->inner->type,
			r->inner->type);
		comperror(err);
		free(c);
		return NULL;
	}

	c->left = l;
	c->right = r;

	struct tac* cmp = Tac();

	switch(c->kind) {
	case COMP_EQUAL:
		cmp->op = strdup("[==]");
		break;
	case COMP_NOTEQUAL:
		cmp->op = strdup("[!=]");
		break;
	}


	tac_printf(&cmp->r, "%s_%%tr%d", exp_get_type(l), l->res_reg);
	tac_printf(&cmp->l, "%s_%%tr%d", exp_get_type(r), r->res_reg);

	cmp->next = NULL;
	c->cmp = cmp;

	struct tac* l_false = Tac();

	switch(c->kind) {
	case COMP_EQUAL:
		l_false->op = strdup("[jne]");
		break;
	case COMP_NOTEQUAL:
		l_false->op = strdup("[je]");
		break;
	}

	tac_printf(&l_false->l, "Lfalse_%d", label_counter);

	l_false->r = strdup("");

	l_false->next = NULL;
	c->l_false = l_false;

	return c;
}

void comp_add_tac(struct comp* c)
{
	tac_add(c->cmp);
	tac_add(c->l_false);
	return;
}

void comp_free(struct comp* c)
{
	exp_free(c->left);
	exp_free(c->right);
	free(c);
	return;
}
