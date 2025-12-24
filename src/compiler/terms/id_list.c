
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#include "symbol.h"
#include "func.h"
#include "id_list.h"
#include "array_index.h"
#include "errormsg.h"
#include "hash_table.h"

struct id_list* ID_List(struct id_list* id0, struct symbol* id1, struct array_index* id1_offset)
{
	struct id_list* node = (struct id_list*)malloc(sizeof(struct id_list));
	node->id = id1;
	node->id_offset = id1_offset;
	node->next = NULL;

	struct id_list* tail = id0;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	tail->next = node;
	return id0;
}

uint8_t validate_id_list(struct id_list* id_ptr)
{
	const struct id_list* p = id_ptr;
	while (p != NULL) {
		if (!p->id) {
			comperror("Internal error: id_list node has NULL id");
			return 1;
		}
		p = p->next;
	}
	return 0;
}

void id_list_free(struct id_list* ids)
{
	if (ids == NULL)
		return;

	id_list_free(ids->next);
	// cleaned up by scope end
	//sym_free(ids->id);
	free(ids);
	return;

}
