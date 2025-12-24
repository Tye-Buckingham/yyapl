#include <string.h>
#include <stdlib.h>
#include "param.h"


struct param* Param(const char* type, const char* name, int pointer, int copy, int num_of)
{
	struct param* p = (struct param*)malloc(sizeof(struct param));
	p->base.type = strdup(type);
	p->name = strdup(name);
	p->pointer = pointer;
	p->num_of = num_of;
	p->copy = copy;
	p->base.next = NULL;
	return p;
}

struct param* param_cpy(struct param* src)
{
	return Param(src->base.type, src->name, src->pointer, src->copy, src->num_of);
}

void param_free(struct param* p)
{
	free(p->base.type);
	free(p->name);
	free(p);
	return;
}
