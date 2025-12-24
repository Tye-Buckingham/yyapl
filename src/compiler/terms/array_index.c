#include "array_index.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "exp.h"
#include "inner_exp.h"

struct array_index* make_int_array_index(int num)
{
	struct array_index* ai = (struct array_index*)malloc(sizeof(struct array_index));
	ai->type = AI_INT;
	ai->u.num = num;
	return ai;
}

struct array_index* make_exp_array_index(struct exp* e)
{
	struct array_index* ai = (struct array_index*)malloc(sizeof(struct array_index));
	ai->type = AI_EXP;
	int char_needed = snprintf(NULL, 0, "%s_%%tr%d", e->inner->type, e->res_reg);
	ai->u.reg = (char*)calloc(char_needed + 1, sizeof(char));
	snprintf(ai->u.reg, char_needed + 1, "%s_%%tr%d", e->inner->type, e->res_reg);
	return ai;

}

void array_index_free(struct array_index* ai)
{
	switch (ai->type) {
	case AI_EXP:
		free(ai->u.reg);
		break;
	case AI_INT:
		break;
	default:
		break;
	}
	return;
}
