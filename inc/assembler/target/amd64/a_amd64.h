#ifndef A_AMD64_H
#define A_AMD64_H

#include <stdint.h>
#include <stdio.h>

struct instruction;
struct operand;

extern int amd64parse(void);
extern FILE* amd64in;

void amd64_emit_instructions(struct instruction* il, FILE* obj_fp);
struct instruction* amd64_get_complete_instruction(
	char* mnemonic,
	const struct operand* op_list,
	uint64_t* LC);

#endif /* A_AMD64_H */
