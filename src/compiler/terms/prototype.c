#include "prototype.h"

#include <string.h>
#include <stdlib.h>

#include "type_list.h"

struct prototype* Prototype(struct type_list* tl, char* rt)
{
	struct prototype* p = (struct prototype*)malloc(sizeof(struct prototype));
	p->type_list = tl;
	p->ret_type = strdup(rt);

	struct type_list* head = tl;

	int count = 0;
	while (head) {
		count++;
		head = head->next;
	}

	p->copies = (int*)calloc(count, sizeof(int));

	return p;
}

int prototype_compare(struct prototype* a, struct prototype* b)
{
	if (strcmp(a->ret_type, b->ret_type) != 0) {
		return 1;
	}

	int num_a = 0;
	int num_b = 0;

	struct type_list* apl = a->type_list;
	struct type_list* bpl = b->type_list;

	if (apl && !bpl) {
		return 1;
	}

	while (apl && bpl) {
		if(strcmp(apl->type, bpl->type) != 0) {
			return 1;
		}
		apl = apl->next;
		bpl = bpl->next;
		num_a++;
		num_b++;
	}

	while (apl) {
		apl = apl->next;
		num_a++;
	}

	while (bpl) {
		bpl = bpl->next;
		num_b++;
	}

	if (num_b != num_a) {
		return 1;
	}

	return 0;

}

struct prototype* prototype_cpy(struct prototype* p)
{
	struct prototype* cp = (struct prototype*)calloc(1, sizeof(struct prototype));
	cp->type_list = type_list_cpy(p->type_list);
	cp->ret_type = strdup(p->ret_type);
	return cp;
}

void prototype_free(struct prototype* p)
{
	free(p->ret_type);
	type_list_free(p->type_list);
	free(p->copies);
	free(p);
	return;
}
