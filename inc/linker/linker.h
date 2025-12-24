#ifndef LINKER_H
#define LINKER_H

#include <stdio.h>
#include <stdint.h>

struct data;
struct instruction;

struct object {
	size_t text_sz;
	size_t data_sz;
	size_t sym_sz;
	size_t reloc_sz;
	uint8_t* text;
	uint8_t* data;
	struct sym* symbols;
	size_t num_syms;
	struct reloc_info* reloc;
	size_t num_reloc;
};

struct linker {
	FILE** in;
	FILE* out;
	struct instruction* text;
	struct entry* data;
};

extern struct linker linker;

int link(char** in, int num_fp, char* out);
struct sym* find_sym(struct object* obj, char* name);

#endif /* LINKER_H */
