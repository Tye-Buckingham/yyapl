#ifndef INSTRUCTION_H
#define INSTRUCTION_H

#include <stddef.h>
#include <stdio.h>

#include "operand.h"

enum section {
	TEXT,
	DATA,
	RODATA
};

enum reloc_type {
	R_X86_64_PC32
};

enum data_seg_type {
	DS_D,
	DS_I
};

struct data_seg {
	uint64_t size;
	enum data_seg_type type;
	union {
		int64_t i;
		double d;
	} u;
};

struct sym {
	struct entry entry;
	enum section section;
	uint32_t location; // 0 for undefined
};

struct reloc_info {
	struct entry entry;
	enum section section;
	uint8_t	offset;  // position of disp32 in code buffer
	enum reloc_type type;
	struct data_seg* ds;
};

// TODO: minimal for generic asm
struct assembled {
    uint8_t bytes[15];
    uint8_t length;
};

// TODO: minimal for generic asm
struct instruction {
	char* mnemonic;
	uint8_t prefixes[3];
	uint8_t prefix_count;
	uint8_t opcode;
	uint8_t operand_count;
	enum operand_type operand_types[4];
	uint8_t has_modrm;
	struct operand* operands;
	struct assembled assembled;
	struct instruction* next;
};

struct instruction* Instruction(void);
int instruction_compare(struct instruction* a, struct instruction* b);
struct reloc_info* Reloc_Info(char* name, struct data_seg* ds);
struct sym* make_sym(char* id, uint64_t loc, enum section sec);


#endif /* INSTRUCTION_H */
