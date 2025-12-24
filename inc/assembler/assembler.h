#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stdio.h>
#include <stdint.h>

#include "instruction.h"

struct reg_info;
struct hash_table;
struct assembled;

#define AMD64 1

struct assembler {
	FILE** asm_fp;
	FILE* obj_fp;
	FILE* list_fp;
	uint64_t data_sz;
	uint8_t* data;
	struct instruction* to_assemble;
	struct hash_table* sym_tab;
	struct hash_table* rel_tab;
	uint8_t pass;
	uint64_t LC;
	int (*parse) (void);
	struct instruction* (*complete_instruction)
		(char* mnemonic,
		 const struct operand* op_list,
		 uint64_t* LC);
};

extern struct assembler assembler;

int assemble(char* in, char* out);

#endif /* ASSEMBLER_H */
