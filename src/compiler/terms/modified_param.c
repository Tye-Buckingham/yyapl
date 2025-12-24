#include "modified_param.h"

#include <stdlib.h>
#include <string.h>

struct modified_param* Modified_Param(int modifiers, char* id)
{
	struct modified_param* mp = (struct modified_param*)malloc(sizeof(struct modified_param));
	mp->modifiers = modifiers;
	mp->id = strdup(id);
	return mp;
}

void modified_param_free(struct modified_param* mp)
{
	free(mp->id);
	free(mp);
	return;
}
