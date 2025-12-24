#include "l_elf.h"

#include <stdio.h>
#include <string.h>

#include "instruction.h"
#include "linker.h"

#include <elf.h>

#define BASE_ADDR   0x400000UL
#define EHDR_SIZE   sizeof(Elf64_Ehdr)
#define PHDR_SIZE   sizeof(Elf64_Phdr)
#define TEXT_OFFSET (EHDR_SIZE + PHDR_SIZE)
//#define ENTRY       (BASE_ADDR + TEXT_OFFSET)
size_t text_vma = BASE_ADDR + 0x1000;  // or whatever you aligned .text to
#define ENTRY text_vma

static uint32_t adjust_location(uint32_t location, size_t rel_offset, size_t segment_base)
{
	return location - (segment_base + rel_offset + 4);
}

static void fixup_elf(struct object* obj, size_t text_offset, size_t data_offset)
{
	struct sym* s = NULL;
	uint32_t location = 0;
	for (int i = 0; i < obj->num_reloc; i++) {
		s = find_sym(obj, obj->reloc[i].entry.name);
		if (!s) {
			printf("SYM NOT FOUND %s\n", obj->reloc[i].entry.name);
			continue; // exit(1);
		}

		printf("fixing up offset %d with location %d\n", obj->reloc[i].offset, s->location);
		switch (s->section) {
		case DATA:
			location = adjust_location(data_offset + s->location, obj->reloc[i].offset, text_offset);
			break;
		case TEXT:
			location = adjust_location(data_offset + s->location, obj->reloc[i].offset, text_offset);
			break;
		}
		switch (obj->reloc[i].type) {
		case DATA:
			memcpy(&obj->data[obj->reloc[i].offset],
			       &location, sizeof(location));
			break;
		case TEXT:
			memcpy(&obj->text[obj->reloc[i].offset],
			       &location, sizeof(location));
			break;
		}
	}
	return;
}

int emit_elf(struct object* obj, char* out)
{

	const char shstrtab[] = "\0.text\0.data\0.shstrtab\0";

	size_t text_offset = (sizeof(Elf64_Ehdr) + 2 * sizeof(Elf64_Phdr) + 0xfff) & ~0xfffUL;
	size_t data_offset = (text_offset + obj->text_sz + 0xfff) & ~0xfffUL;
	size_t text_vma = BASE_ADDR;             // e.g., 0x400000, already page-aligned
	size_t data_vma = (text_vma + obj->text_sz + 0xfff) & ~0xfffUL;
	size_t shstrtab_offset = data_offset + obj->data_sz;
	size_t shdr_offset = (shstrtab_offset + sizeof(shstrtab) + 7) & ~7UL;

	Elf64_Ehdr ehdr = {
		.e_ident = {
			ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3,
			ELFCLASS64,
			ELFDATA2LSB,
			EV_CURRENT,
			ELFOSABI_SYSV,
			0,
			0, 0, 0, 0, 0, 0, 0
		},
		.e_type      = ET_EXEC,
		.e_machine   = EM_X86_64,
		.e_version   = EV_CURRENT,
		.e_entry     = ENTRY,
		.e_phoff     = EHDR_SIZE,
		.e_shoff     = shdr_offset,
		.e_flags     = 0,
		.e_ehsize    = EHDR_SIZE,
		.e_phentsize = PHDR_SIZE,
		.e_phnum     = 2,
		.e_shentsize = sizeof(Elf64_Shdr),
		.e_shnum     = 4,
		.e_shstrndx  = 3
	};

	Elf64_Phdr phdr[2] = { 0 };

	phdr[0].p_type   = PT_LOAD;
	phdr[0].p_flags  = PF_R | PF_X;
	phdr[0].p_offset = text_offset;
	phdr[0].p_vaddr  = text_vma;
	phdr[0].p_paddr  = text_vma;
	phdr[0].p_filesz = obj->text_sz;
	phdr[0].p_memsz  = obj->text_sz;
	phdr[0].p_align  = 0x1000;

	size_t data_file_offset = EHDR_SIZE + 2*PHDR_SIZE + obj->text_sz;
	size_t data_vaddr       = (BASE_ADDR + 0x1000) & ~0xfffUL; // align to next page

	phdr[1].p_type   = PT_LOAD;
	phdr[1].p_flags  = PF_R | PF_W;
	phdr[1].p_offset = data_offset;
	phdr[1].p_vaddr  = data_vma;
	phdr[1].p_paddr  = data_vma;
	phdr[1].p_filesz = obj->data_sz;
	phdr[1].p_memsz  = (obj->data_sz + 0xfff) & ~0xfffUL;
	phdr[1].p_align  = 0x1000;

	Elf64_Shdr shdr[4] = {0};

	shdr[0] = (Elf64_Shdr){0};

	shdr[1].sh_name      = 1;
	shdr[1].sh_type      = SHT_PROGBITS;
	shdr[1].sh_flags     = SHF_ALLOC | SHF_EXECINSTR;
	shdr[1].sh_addr      = BASE_ADDR + text_offset;
	shdr[1].sh_offset    = text_offset;
	shdr[1].sh_size      = obj->text_sz;
	shdr[1].sh_addralign = 16;

	shdr[2].sh_name      = 7;
	shdr[2].sh_type      = SHT_PROGBITS;
	shdr[2].sh_flags     = SHF_ALLOC | SHF_WRITE;
	shdr[2].sh_addr      = BASE_ADDR + data_offset;
	shdr[2].sh_offset    = data_offset;
	shdr[2].sh_size      = obj->data_sz;
	shdr[2].sh_addralign = 8;

	shdr[3].sh_name      = 13;
	shdr[3].sh_type      = SHT_STRTAB;
	shdr[3].sh_flags     = 0;
	shdr[3].sh_addr      = 0;
	shdr[3].sh_offset    = data_offset + obj->data_sz;
	shdr[3].sh_size      = sizeof(shstrtab);
	shdr[3].sh_addralign = 1;


	fixup_elf(obj, text_offset, data_offset);


	FILE* out_fp = fopen(out, "wb");

	fwrite(&ehdr, sizeof(ehdr), 1, out_fp);
	fwrite(phdr, sizeof(phdr), 1, out_fp);

	size_t text_pad = text_offset - ftell(out_fp);
	for(size_t i=0; i<text_pad; i++) fputc(0, out_fp);

	fwrite(obj->text, obj->text_sz, 1, out_fp);

	size_t data_pad = data_offset - ftell(out_fp);
	for(size_t i=0; i<data_pad; i++) fputc(0, out_fp);

	fwrite(obj->data, obj->data_sz, 1, out_fp);

	size_t shstrtab_pad = shstrtab_offset - ftell(out_fp);
	for(size_t i=0; i<shstrtab_pad; i++) fputc(0, out_fp);

	fwrite(shstrtab, sizeof(shstrtab), 1, out_fp);

	size_t shdr_pad = shdr_offset - ftell(out_fp);
	for(size_t i=0; i<shdr_pad; i++) fputc(0, out_fp);

	fwrite(shdr, sizeof(shdr), 1, out_fp);

	printf("Created elf %s with %ld text bytes and %ld data bytes\n", out, obj->text_sz, obj->data_sz);

	fclose(out_fp);
	return 0;
}
