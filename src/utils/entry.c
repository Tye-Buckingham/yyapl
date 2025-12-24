#include "entry.h"

#include <string.h>
#include <stdlib.h>


void Entry(struct entry* e, const char* name, int scope)
{
	e->scope = scope;
	e->name = strdup(name);
	return;
}

uint8_t entry_equal(struct entry* s0, struct entry* s1)
{
	return strcmp(s0->name, s1->name);
}

void entry_free(struct entry* e)
{
	free(e->name);
	return;
}
