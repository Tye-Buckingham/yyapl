#include "assembler.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "a_amd64.h"
#include "hash_table.h"
#include "instruction.h"

extern int TARGET;

struct assembler assembler;

static FILE* get_intermediate_file(char* out)
{
	char interfile[256] = { 0 };
	strncpy(interfile, out, sizeof(interfile));
	char* dot = strrchr(interfile, '.');
	*(dot + 2) = '\0';
	*(dot + 1) = 'i';

	FILE* int_fp = fopen(interfile, "w");
	printf("writing intermediate to %s\n", interfile);
	return int_fp;
}

static FILE* get_listings_file(char* out)
{
	char listfile[256] = { 0 };
	strncpy(listfile, out, sizeof(listfile));
	char* dot = strrchr(listfile, '.');
	*(dot + 2) = '\0';
	*(dot + 1) = 'l';

	FILE* list_fp = fopen(listfile, "w");
	printf("writing intermediate to %s\n", listfile);
	return list_fp;
}

static int emit_listings(void)
{
	struct entry* entry = NULL;
	struct reloc_info* ri = NULL;
	struct sym* s = NULL;
	FILE* out = assembler.list_fp;

	while ((entry = get_next(assembler.sym_tab, (struct entry*)entry))) {
		s = (struct sym*)entry;
		fprintf(out, "SYM %s %d\n", s->entry.name, s->location);
	}
	while ((entry = get_next(assembler.rel_tab, (struct entry*)entry))) {
		ri = (struct reloc_info*)entry;
		fprintf(out, "RELC %s %d %d %d\n", ri->entry.name,
			ri->section, ri->offset,
			ri->type);
		continue;
		fprintf(out, "%ld ", ri->ds->size);
		switch (ri->ds->type) {
		case DS_D:
			fprintf(out, "%lf \n", ri->ds->u.d);
			break;
		case DS_I:
			fprintf(out, "%ld \n", ri->ds->u.i);
			break;
		}
	}
	return 0;
}

static size_t get_text_sz(struct instruction* text)
{
	size_t text_sz = 0;
	struct instruction* head = text;
	while (head) {
		if (!head->assembled.length) {
			head = head->next;
			continue;
		}
		text_sz += head->assembled.length;
		head = head->next;
	}
	return text_sz;
}

static size_t get_symtab_sz(struct hash_table* symtab)
{
	struct entry* entry = NULL;
	struct sym* s = NULL;
	size_t symtab_sz = 0;
	while ((entry = get_next(symtab, (struct entry*)entry))) {
		s = (struct sym*)entry;
		symtab_sz += strlen(s->entry.name) + sizeof(uint16_t);
		symtab_sz += sizeof(s->section);
		symtab_sz += sizeof(s->location);
	}
	return symtab_sz;

}

static size_t get_reloc_sz(struct hash_table* reloctab)
{
	struct entry* entry = NULL;
	struct reloc_info* ri = NULL;
	size_t reloctab_sz = 0;
	while ((entry = get_next(reloctab, (struct entry*)entry))) {
		ri = (struct reloc_info*)entry;

		if (!ri->offset) { continue; }

		reloctab_sz += strlen(ri->entry.name) + sizeof(uint16_t);

		reloctab_sz += sizeof(ri->section);
		reloctab_sz += sizeof(ri->offset);
		reloctab_sz += sizeof(ri->type);

		reloctab_sz += sizeof(ri->ds->size);
		reloctab_sz += sizeof(ri->ds->type);
		reloctab_sz += sizeof(ri->ds->u);
	}
	return reloctab_sz;

}

static void write_reloc(struct reloc_info* ri, FILE* obj_fp)
{
	struct data_seg zero_ds = {0};
	uint16_t name_len = strlen(ri->entry.name);
	printf("RELOC %s\n", ri->entry.name);

	if (!ri->offset) { printf("returning RELOC %s\n", ri->entry.name); return; }

	printf("writing RELOC %s\n", ri->entry.name);

	fwrite(&name_len, sizeof(name_len), 1, obj_fp);
	fwrite(ri->entry.name, 1, strlen(ri->entry.name), obj_fp);

	fwrite(&ri->section, sizeof(ri->section), 1, obj_fp);
	fwrite(&ri->offset, sizeof(ri->offset), 1, obj_fp);
	fwrite(&ri->type, sizeof(ri->type), 1, obj_fp);


	if (!ri->ds) {
		printf("NO DS\n");
		fwrite(&zero_ds.size, sizeof(zero_ds.size), 1, obj_fp);
		fwrite(&zero_ds.type, sizeof(zero_ds.type), 1, obj_fp);
		fwrite(&zero_ds.u, sizeof(zero_ds.u), 1, obj_fp);
	}
	else {
		fwrite(&ri->ds->size, sizeof(ri->ds->size), 1, obj_fp);
		fwrite(&ri->ds->type, sizeof(ri->ds->type), 1, obj_fp);
		fwrite(&ri->ds->u, sizeof(ri->ds->u), 1, obj_fp);
	}

	return;
}

static void write_sym(struct sym* s, FILE* obj_fp)
{
	uint16_t name_len = strlen(s->entry.name);
	fwrite(&name_len, sizeof(name_len), 1, obj_fp);
	fwrite(s->entry.name, 1, strlen(s->entry.name), obj_fp);
	fwrite(&s->section, sizeof(s->section), 1, obj_fp);
	fwrite(&s->location, sizeof(s->location), 1, obj_fp);
	return;
}

static int emit_object(struct assembler* a)
{
	struct entry* entry = NULL;
	uint64_t lc = 0;
	struct instruction* head = a->to_assemble;
	FILE* obj_fp = a->obj_fp;

	// write sizes first
	size_t text_sz = get_text_sz(head);
	size_t data_sz = a->data_sz;
	size_t sym_sz = get_symtab_sz(a->sym_tab);
	size_t reloc_sz = get_reloc_sz(a->rel_tab);

	printf("text %ldB\ndata %ldB\nsym %ldB\nreloc %ldB\n", text_sz, data_sz, sym_sz, reloc_sz);

	fwrite(&sym_sz, sizeof(sym_sz), 1, obj_fp);
	fwrite(&reloc_sz, sizeof(reloc_sz), 1, obj_fp);
	fwrite(&text_sz, sizeof(text_sz), 1, obj_fp);
	fwrite(&data_sz, sizeof(data_sz), 1, obj_fp);

	// write sym
	entry = NULL;
	struct sym* s = NULL;
	while ((entry = get_next(a->sym_tab, (struct entry*)entry))) {
		s = (struct sym*)entry;
		write_sym(s, obj_fp);
	}

	// write reloc
	struct reloc_info* ri = NULL;
	while ((entry = get_next(a->rel_tab, (struct entry*)entry))) {
		ri = (struct reloc_info*)entry;
		write_reloc(ri, obj_fp);
	}

	// write text
	while (head) {
		if (!head->assembled.length) {
			head = head->next;
			continue;
		}
		printf("%lx: ", lc);
		for(uint8_t i = 0; i < head->assembled.length; i++) {
			printf("%02x ", head->assembled.bytes[i]);
		}
		fwrite(head->assembled.bytes, 1, head->assembled.length, obj_fp);
		printf("\n");
		lc += head->assembled.length;
		head = head->next;
	}

	// write .data
	fwrite(a->data, 1, data_sz, obj_fp);

	return 0;
}

int assemble(char* in, char* out)
{
	assembler.rel_tab = HashTable(1024);
	assembler.sym_tab = HashTable(1024);
	assembler.data_sz = 0;
	assembler.data = NULL;

	FILE* in_fp = fopen(in, "r");
	if (!in_fp) {
		printf("failed to open %s\n", in);
		return 1;
	}
	FILE* out_fp = fopen(out, "wb");
	if (!out_fp) {
		printf("failed to open %s\n", out);
		fclose(in_fp);
		return 1;
	}
	FILE* inter_fp = get_intermediate_file(out);
	if (!inter_fp) {
		printf("failed to open inter\n");
		fclose(in_fp);
		fclose(out_fp);
		return 1;
	}

	if (TARGET == AMD64) {
		assembler.asm_fp = &amd64in;
		assembler.parse = amd64parse;
		assembler.complete_instruction = amd64_get_complete_instruction;
	}

	assembler.obj_fp = out_fp;
	for(assembler.pass = 0; assembler.pass < 3; assembler.pass++) {
		*(assembler.asm_fp) = fopen(in, "r");
		assembler.parse();
		fclose(*(assembler.asm_fp));
	}

	emit_object(&assembler);

	assembler.list_fp = get_listings_file(out);
	emit_listings();

	fclose(out_fp);
	fclose(assembler.list_fp);

	return 0;
}
