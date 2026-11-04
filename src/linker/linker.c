#include "linker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "instruction.h"

#include "l_elf.h"

struct linker linker;

static void append_text(struct object* obj, size_t text_sz, FILE* fp)
{
	if (!text_sz) { return; }

	if (!obj->text_sz) {
		obj->text = (uint8_t*)malloc(text_sz);
	}
	else {
		obj->text = (uint8_t*)realloc(obj->text, obj->text_sz+text_sz);
	}
	fread(&obj->text[obj->text_sz], 1, text_sz, fp);
	return;
}

static void append_data(struct object* obj, size_t data_sz, FILE* fp)
{
	if (!data_sz) { return; }

	if (!obj->data_sz) {
		obj->data = (uint8_t*)malloc(data_sz);
	}
	else {
		obj->data = (uint8_t*)realloc(obj->data, obj->data_sz+data_sz);
	}
	fread(&obj->data[obj->data_sz], 1, data_sz, fp);
	return;
}

static char* read_name(FILE* in)
{
	char* name = NULL;
	uint16_t len = 0;
	fread(&len, sizeof(len), 1, in);
	name = (char*)malloc(sizeof(char) * (len + 1));
	fread(name, 1, len, in);
	name[len] = '\0';
	return name;
}

static void append_syms(struct object* obj, size_t sym_sz, FILE* fp)
{
	if (!sym_sz) { return; }

	size_t read = 0;

	if (!obj->num_syms) {
		obj->num_syms = 1;
		obj->symbols = (struct sym*)malloc(sizeof(struct sym));
	}
	else {
		obj->num_syms++;
		obj->symbols = (struct sym*)realloc(obj->symbols, obj->num_syms * sizeof(struct sym));
	}

	while (1) {
		struct sym* s = &obj->symbols[obj->num_syms - 1];
		// get the sym's name
		s->entry.type = ENTRY_SYMBOL;
		s->entry.name = read_name(fp);
		read += sizeof(uint16_t) + strlen(s->entry.name);
		read += fread(&s->section, 1, sizeof(s->section), fp);
		read += fread(&s->location, 1, sizeof(s->location), fp);
		switch (s->section) {
		case TEXT:
			s->location += obj->text_sz;
			break;
		case DATA:
			s->location += obj->data_sz;
			break;
		case RODATA:
			fprintf(stderr, "linker: .rodata symbols are not supported (%s)\n", s->entry.name);
			exit(1);
		}

		// stops adding extra at the end
		if (read < sym_sz) {
			obj->symbols = (struct sym*)realloc(obj->symbols, ((++obj->num_syms) * sizeof(struct sym)));
		}
		else {
			break;
		}

	}
	return;
}

static void append_reloc(struct object* obj, size_t reloc_sz, FILE* fp)
{
	if (!reloc_sz) { return; }

	size_t read = 0;

	if (!obj->reloc_sz) {
		obj->num_reloc = 1;
		obj->reloc = (struct reloc_info*)malloc(sizeof(struct reloc_info));
	}
	else {
		obj->num_reloc++;
		obj->reloc = (struct reloc_info*)realloc(obj->reloc, obj->num_reloc * sizeof(struct reloc_info));
	}

	while (1) {
		struct reloc_info* ri = &obj->reloc[obj->num_reloc - 1];
		// get the sym's name
		ri->entry.type = ENTRY_REFERENCE;
		ri->entry.name = read_name(fp);
		printf("RELOC %s\n", ri->entry.name);
		read += sizeof(uint16_t) + strlen(ri->entry.name);

		read += fread(&ri->section, 1, sizeof(ri->section), fp);
		read += fread(&ri->offset, 1, sizeof(ri->offset), fp);
		switch (ri->section) {
		case TEXT:
			ri->offset += obj->text_sz;
			break;
		case DATA:
			ri->offset += obj->data_sz;
			break;
		case RODATA:
			fprintf(stderr, "linker: relocations in .rodata are not supported (%s)\n", ri->entry.name);
			exit(1);
		}
		read += fread(&ri->type, 1, sizeof(ri->type), fp);

		ri->ds = (struct data_seg*)calloc(1, sizeof(struct data_seg));
		read += fread(&ri->ds->size, 1, sizeof(ri->ds->size), fp);
		read += fread(&ri->ds->type, 1, sizeof(ri->ds->type), fp);
		read += fread(&ri->ds->u, 1, sizeof(ri->ds->u), fp);

		// stops adding extra at the end
		if (read < reloc_sz) {
			obj->reloc = (struct reloc_info*)realloc(obj->reloc, ((++obj->num_reloc) * sizeof(struct reloc_info)));
		}
		else {
			break;
		}

	}

	return;
}

static void append_obj_fp(char* f, struct object* obj)
{
	FILE* fp = fopen(f, "r");
	size_t text_sz = 0;
	size_t data_sz = 0;
	size_t sym_sz = 0;
	size_t reloc_sz = 0;

	fread(&sym_sz, sizeof(sym_sz), 1, fp);
	fread(&reloc_sz, sizeof(reloc_sz), 1, fp);
	fread(&text_sz, sizeof(text_sz), 1, fp);
	fread(&data_sz, sizeof(data_sz), 1, fp);

	append_syms(obj, sym_sz, fp);
	obj->sym_sz += sym_sz;

	append_reloc(obj, reloc_sz, fp);
	obj->reloc_sz += reloc_sz;

	append_text(obj, text_sz, fp);
	obj->text_sz += text_sz;

	append_data(obj, data_sz, fp);
	obj->data_sz += data_sz;

	fclose(fp);
	return;
}

struct sym* find_sym(struct object* obj, char* name)
{
	struct sym* s = NULL;
	for (size_t i = 0; i < obj->num_syms; i++) {
		if (strcmp(obj->symbols[i].entry.name, name) == 0) {
			s = &obj->symbols[i];
			break;
		}
	}
	return s;
}

int link(char** in, int num_fp, char* out)
{
	struct object obj = { 0 };
	for (int i = 0; i < num_fp; i++) {
		append_obj_fp(in[i], &obj);
	}
	emit_elf(&obj, out);
	return 0;
}
