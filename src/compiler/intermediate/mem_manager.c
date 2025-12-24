#include "mem_manager.h"

#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>

#include "tac.h"

struct mem_loc* Mem_Loc(void)
{
	return (struct mem_loc*)calloc(1, sizeof(struct mem_loc));
}

struct mem_map* Mem_Map(void)
{
	return (struct mem_map*)calloc(1, sizeof(struct mem_map));
}

struct mem_map* mm_remove_mem_map(struct mem_map* mp, char* name)
{
	struct mem_map* temp = mp;
	struct mem_map* prev = NULL;

	while (temp && strcmp(name, temp->sym) != 0) {
		prev = temp;
		temp = temp->next;
	}

	if (!temp)
		return mp;

	if (!prev) {
		mp = temp->next;
	} else {
		prev->next = temp->next;
	}


	free(temp->mem);
	free(temp->sym);
	free(temp);
	return mp;
}

void mm_clear_mem_map(struct mem_map* mp)
{
	if (!mp) {
		return;
	}

	free(mp->next);
	free(mp->mem);
	free(mp->sym);
	free(mp);
	return;
}

static char* combine_map_and_offset(char* mapped, char* offset)
{
	// +2 for '\0' and '+'
	int len = strlen(mapped) + strlen(offset) + 2;
	char* combined = (char*)calloc(len, sizeof(char));
	strcat(combined, mapped);
	strcat(combined, "+");
	strcat(combined, offset);
	return combined;
}

char* mm_get_mapped_mem(struct mem_map* mp, char* name)
{
	struct mem_map* temp = mp;
	char* sub = NULL;
	char* stripped_name = strdup(name);
	if ((sub = strstr(stripped_name, "+"))) {
		*(sub) = '\0';
	}
	while (temp) {
		if (strcmp(stripped_name, temp->sym) == 0) {
			if (sub) {
				char* res = combine_map_and_offset(temp->mem, ++sub);
				free(stripped_name);
				return res;
			}
			free(stripped_name);
			return strdup(temp->mem);
		}
		temp = temp->next;
	}
	free(stripped_name);
	return strdup(name);
}

char* mm_get_mapped_sym(struct mem_map* mp, char* mem)
{
	struct mem_map* temp = mp;
	while (temp) {
		if (strcmp(mem, temp->mem) == 0) {
			return temp->sym;
		}
		temp = temp->next;
	}
	return mem;
}

struct mem_map* mm_add_mem_map(struct mem_map* mp, char* sym, char* mem)
{
	struct mem_map* temp = mp;
	struct mem_map* new = Mem_Map();
	new->next = NULL;
	new->sym = strdup(sym);
	new->mem = strdup(mem);

	if (!mp) {
		printf("getting new\n");
		return new;
	}

	while (temp->next) {
		temp = temp->next;
	}

	temp->next = new;
	return mp;
}

void mem_map_free(struct mem_map* mp)
{
	if (!mp) {
		return;
	}
	mem_map_free(mp->next);
	free(mp->mem);
	free(mp->sym);
	free(mp);
	return;
}

struct mem_loc* mm_update_sym_loc(struct mem_loc* ml, char* mapped_sym, char* mem_loc)
{
	struct mem_loc* temp = ml;
	struct mem_loc* new = Mem_Loc();
	new->next = NULL;
	new->mapped_sym = strdup(mapped_sym);
	new->mem_loc = strdup(mem_loc);

	if (!ml) {
		return new;
	}

	while (temp->next) {
		if (strcmp(temp->mapped_sym, mapped_sym) == 0) {
			free(temp->mem_loc);
			temp->mem_loc = strdup(mem_loc);
			return ml;
		}
		temp = temp->next;
	}

	temp->next = new;
	return ml;
}

char* mm_get_sym_loc(struct mem_loc* ml, char* mapped_sym)
{
	struct mem_loc* temp = ml;
	while (temp) {
		if (strcmp(mapped_sym, temp->mapped_sym) == 0) {
			return temp->mem_loc;
		}
		temp = temp->next;
	}

	return mapped_sym;
}

void mem_loc_free(struct mem_loc* ml)
{
	if (!ml) {
		return;
	}
	mem_loc_free(ml->next);
	free(ml->mapped_sym);
	free(ml->mem_loc);
	free(ml);
	return;
}
