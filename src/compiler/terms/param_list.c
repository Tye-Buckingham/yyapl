#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "param_list.h"
#include "param.h"
#include "symbol.h"
#include "tac.h"
#include "hash_table.h"
#include "mem_manager.h"


struct param* Param_List(struct param* id0, struct param* id1)
{
	struct param* node = id1;
	node->base.next = NULL;

	struct param* tail = id0;
	while (tail->base.next) {
		tail = tail->base.next;
	}
	tail->base.next = node;
	return id0;
}

struct param* param_list_cpy(struct param* id)
{
	if (id == NULL)
		return NULL;

	struct param* cp = param_cpy(id);
	cp->base.next = NULL;

	struct param* curr = id->base.next;
	struct param* tail = cp;

	while (curr != NULL) {
		struct param* new_node = param_cpy(curr);
		new_node->base.next = NULL;

		tail->base.next = new_node;
		tail = new_node;
		curr = curr->base.next;
	}

	return cp;
}

void param_list_add_tac(struct param* ids)
{
	struct tac* map;
	struct param* i = ids;

	while (i != NULL) {
		map = Tac();
		map->op = strdup("map");
		map->l = strdup(i->name);
		if (!i->pointer) {
			tac_printf(&map->r, "%s_%%ar%d", i->base.type, get_reg(i->base.type));
		}
		else {
			tac_printf(&map->r, "%s_(%%ar%d)", "int", get_reg(i->base.type));
		}
		tac_add(map);
		i = i->base.next;
		tac_free(map);
	}

	return;
}

int* param_list_get_copies(struct param* pl)
{
	int* res = NULL;
	int count = 0;
	int i = 0;
	struct param* head = pl;
	while (head) {
		count++;
		head = head->base.next;
	}

	res = (int*)malloc(count * sizeof(int));

	head = pl;

	while (head) {
		res[i] = head->copy;
		head = head->base.next;
	}

	return res;
}

void param_list_add_to_stack(struct param* ids, struct hash_table* sym_table, int current_scope)
{
	struct param* i = ids;
	struct symbol* sym;

	while (i != NULL) {
		sym = (struct symbol*)ht_lookup(sym_table, ids->name, current_scope+1);
		stack_add_symbol(sym);
		i = i->base.next;
	}

	return;
}

void param_list_free(struct param* ids)
{
	if (!ids)
		return;

	param_list_free(ids->base.next);
	param_free(ids);
	return;
}
