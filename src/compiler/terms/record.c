#include "record.h"

#include <stdlib.h>
#include <string.h>

#include "declare_list.h"
#include "symbol.h"
#include "hash_table.h"

struct record* Record(char* id, struct declare_list* dl)
{
	struct record* r = (struct record*)malloc(sizeof(struct record));
	Entry(&r->entry, id, 0);
	r->elements = dl;
	return r;

}

struct symbol* get_record_element(struct record* r, char* id)
{
	struct declare_list* head = r->elements;
	while (head) {
		if (strcmp(id, head->declare->entry.name) == 0) {
			return head->declare;
		}
		head = head->next;
	}
	return NULL;
}

void record_free(struct record* r)
{
	declare_list_free(r->elements);
	entry_free(&r->entry);
	free(r);
	return;
}
