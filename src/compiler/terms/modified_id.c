#include "modified_id.h"

#include <stdlib.h>
#include <string.h>

struct modified_id* Modified_ID(int modifiers, char* id)
{
	struct modified_id* mi = (struct modified_id*)malloc(sizeof(struct modified_id));
	mi->modifiers = modifiers;
	mi->id = strdup(id);
	return mi;
}

void modified_id_free(struct modified_id* mi)
{
	free(mi->id);
	free(mi);
	return;
}
