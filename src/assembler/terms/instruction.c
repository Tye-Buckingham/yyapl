#include "instruction.h"

#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>

struct instruction* Instruction(void)
{
	return  (struct instruction*)calloc(1, sizeof(struct instruction));
}

struct assembled* Assembled(void)
{
	return (struct assembled*)calloc(1, sizeof(struct assembled));
}

struct reloc_info* Reloc_Info(char* name, struct data_seg* ds)
{
	struct reloc_info* ri = (struct reloc_info*)calloc(1, sizeof(struct reloc_info));
	Entry(&ri->entry, name, 0);
	ri->entry.type = ENTRY_REFERENCE;
	ri->ds = ds;
	return ri;
}

struct sym* make_sym(char* id, uint64_t loc, enum section sec)
{
	struct sym* s = (struct sym*)malloc(sizeof(struct sym));
	Entry(&s->entry, id, 0);
	s->section = sec;
	s->location = loc;
	return s;
}

int instruction_compare(struct instruction* a, struct instruction* b)
{
	char* a_strip = a->mnemonic;
	char* b_strip = b->mnemonic;

	while (*a_strip && isspace(*a_strip)) a_strip++;
	while (*b_strip && isspace(*b_strip)) b_strip++;

	if (strcmp(a_strip, b_strip) != 0) {
		return 1;
	}
	if (a->operand_count != b->operand_count) {
		return 2;
	}
	for (uint8_t i = 0; i < a->operand_count; i++) {
		if (!(a->operand_types[i] & b->operand_types[i])) {
			return 3;
		}
	}
	return 0;

}
