#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "cond.h"
#include "scope.h"
#include "comp.h"
#include "and.h"
#include "or.h"
#include "exp.h"

#include "tac.h"
#include "hash_table.h"


struct cond* Cond(enum cond_rval_type t, void* value, struct scope* s)
{
	struct cond* a = (struct cond*)malloc(sizeof(struct cond));
	if (!a) {
		fprintf(stderr, "malloc failed\n");
		exit(1);
	}
	a->scope = s;
	a->type = t;

	switch (t) {
        case COND_RVALUE_EXP:
		a->rval.exp = (struct exp*)value;
		break;
        case COND_RVALUE_AND:
		a->rval.and = (struct and*)value;
		break;
        case COND_RVALUE_OR:
		a->rval.or = (struct or*)value;
		break;
        case COND_RVALUE_COMP:
		a->rval.comp = (struct comp*)value;
		break;
        default:
		fprintf(stderr, "Unknown cond rval type\n");
		free(a);
		return NULL;
	}

	return a;
}

void cond_free(struct cond* c)
{
	switch (c->type) {
        case COND_RVALUE_EXP:
		exp_free(c->rval.exp);
		break;
	case COND_RVALUE_COMP:
		comp_free(c->rval.comp);
		break;
        case COND_RVALUE_AND:
		break;
        case COND_RVALUE_OR:
		break;
	}
	scope_free(c->scope);
	free(c);

	return;
}

static void activate_cmp(char** cmp)
{
	char temp[4];
	const char* start;
	const char* end;
	size_t len = 0;
	start = strchr(*cmp, '[');
	end = strchr(*cmp, ']');
	len = end - start - 1;
	memcpy(temp, start + 1, len);
	temp[len] = '\0';

	free(*cmp);
	*cmp = strdup(temp);
	return;
}

static void add_false_label(void)
{
	struct tac* t = Tac();

	t->op = strdup("L");
	t->r = strdup("");

	// TODO: fragile
	tac_printf(&t->l, "Lfalse_%d:", label_counter++);

	tac_add(t);

	return;
}

/*
 *     cmp
 *     je .Ltrue
 *     jmp .Lend
 * .Ltrue:
 *     <scope>
 * .Lend:
 *     ...
 */
void cond_add_tac(struct cond* c)
{

	switch (c->type) {
        case COND_RVALUE_EXP:
		activate_cmp(&c->rval.exp->cmp->op);
		activate_cmp(&c->rval.exp->l_false->op);
		break;
        case COND_RVALUE_AND:
		activate_cmp(&c->rval.and->cmp->op);
		activate_cmp(&c->rval.and->l_false->op);
		break;
        case COND_RVALUE_OR:
		activate_cmp(&c->rval.or->cmp->op);
		activate_cmp(&c->rval.or->l_false->op);
		break;
        case COND_RVALUE_COMP:
		activate_cmp(&c->rval.comp->cmp->op);
		activate_cmp(&c->rval.comp->l_false->op);
		break;
	}

	add_false_label();

	return;
}
