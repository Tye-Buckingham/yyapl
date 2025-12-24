#include "type_list.h"

#include <stdlib.h>
#include <string.h>

#include "param.h"
#include "param_list.h"

struct type_list* Type_List(struct type_list* id0, char* id1)
{
	struct type_list* node = (struct type_list*)malloc(sizeof(struct type_list));
	node->type = strdup(id1);
	node->next = NULL;

	struct type_list* tail = id0;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	tail->next = node;
	return id0;
}

struct type_list* type_list_cpy(struct type_list* id)
{
	struct type_list* cp = (struct type_list*)malloc(sizeof(struct type_list));
	struct type_list* curr = id;
	struct type_list* new = cp;
	while (curr != NULL) {
		new->next = NULL;
		new->type = strdup(curr->type);
		new = new->next;
		curr = curr->next;
	}

	return cp;

}

struct type_list* type_list_from_param_list(struct param* pl)
{
	if (!pl) {
		return NULL;
	}
	struct type_list* node = malloc(sizeof(struct type_list));
	node->type = strdup(pl->base.type);
	node->next = NULL;

	struct param* head = pl->base.next;

	while (head) {
		node = Type_List(node, pl->base.type);
		head = head->base.next;
	}

	return node;

}

void type_list_free(struct type_list* tl)
{
	if (tl == NULL)
		return;

	type_list_free(tl->next);
	free(tl->type);
	free(tl);

	return;
}
