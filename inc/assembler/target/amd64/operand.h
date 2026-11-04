#ifndef OPERAND_H
#define OPERAND_H

#include <stdint.h>
#include <stddef.h>

#include "entry.h"

enum reg_class {
	REGCLASS_NONE = 0,
	REGCLASS_GPB,
	REGCLASS_GP64,
	REGCLASS_XMM,
	REGCLASS_RIP
};

enum operand_type {
	OP_TYPE_REG = 1,
	OP_TYPE_MEM = 2,
	OP_TYPE_SEG = 4,
	OP_TYPE_IMM_8  = 8,
	OP_TYPE_IMM_16 = 16,
	OP_TYPE_IMM_32 = 32,
	OP_TYPE_IMM_64 = 64,
	OP_TYPE_IMM = OP_TYPE_IMM_8 | OP_TYPE_IMM_16 | OP_TYPE_IMM_32 | OP_TYPE_IMM_64,
};

struct macro_offset {
	struct entry entry;
	int32_t offset;
};

struct reg_info {
	char* name;
	enum reg_class cls;
	uint8_t id;
	uint8_t ext;
};

/* base_reg/index_reg hold the full 4-bit register number (id | ext << 3) */
#define MEM_NO_REG 0xFF

struct mem_info {
	uint8_t base_reg;  // MEM_NO_REG for none or %rip
	uint8_t index_reg; // MEM_NO_REG for none
	int32_t disp;
	uint8_t scale;
	struct reloc_info* reloc;
};

struct imm_info {
	int64_t val;
};

struct operand {
	enum operand_type type;
	struct operand* next;
	union {
		int ref;
		struct reg_info reg;
		struct mem_info mem;
		struct imm_info imm;
	} u;
	uint8_t deref;
};

struct macro_offset* Macro_Offset(char* name, uint64_t offset);
struct operand* make_mem_operand(char* base, char* index, struct mem_info* disp, int scale);
struct operand* make_reg_operand(char* reg);
struct operand* make_imm_operand(int value);
struct data_seg* make_quad_data_seg(int64_t val);
struct data_seg* make_dbl_data_seg(double val);

#endif /* OPERAND_H */
