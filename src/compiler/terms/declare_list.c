#include "declare_list.h"

#include <stdlib.h>

#include "declare.h"
#include "symbol.h"

struct declare_list* Declare_List(struct declare_list* dl, struct symbol* d)
{
	struct declare_list* node = (struct declare_list*)malloc(sizeof(struct declare_list));
	node->declare = d;
	node->next = NULL;

	struct declare_list* tail = dl;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	tail->next = node;
	return dl;
}

void declare_list_free(struct declare_list* d)
{
	if (d == NULL)
		return;

	declare_list_free(d->next);
	// cleaned up by scope end
	//sym_free(ids->arg);
	sym_free(d->declare);
	free(d);
	return;

}
