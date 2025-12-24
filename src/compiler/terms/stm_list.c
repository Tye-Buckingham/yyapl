#include <stdlib.h>

#include "stm_list.h"
#include "stm.h"

struct stm_list* Stm_List(struct stm_list* stm0, struct stm* stm1)
{
	struct stm_list* node = (struct stm_list*)malloc(sizeof(struct stm_list));
	node->stm = stm1;
	node->next = NULL;

	struct stm_list* tail = stm0;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	tail->next = node;
	return stm0;
}

void stm_list_free(struct stm_list* stms)
{
	if (!stms)
		return;

	stm_list_free(stms->next);
	stm_free(stms->stm);
	free(stms);
	return;
}
