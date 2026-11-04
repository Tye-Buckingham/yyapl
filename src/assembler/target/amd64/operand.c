#include "operand.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "entry.h"
#include "instruction.h"

static struct reg_info regs[] = {
	(struct reg_info){"%rdi", REGCLASS_GP64, 7, 0},
	(struct reg_info){"%rsi", REGCLASS_GP64, 6, 0},
	(struct reg_info){"%rdx", REGCLASS_GP64, 2, 0},
	(struct reg_info){"%rcx", REGCLASS_GP64, 1, 0},
	(struct reg_info){"%r8", REGCLASS_GP64, 0, 1},

	(struct reg_info){"%dil", REGCLASS_GPB, 7, 0},
        (struct reg_info){"%sil", REGCLASS_GPB, 6, 0},
	(struct reg_info){"%dl", REGCLASS_GPB, 2, 0},
	(struct reg_info){"%cl", REGCLASS_GPB, 1, 0},
	(struct reg_info){"%r8b", REGCLASS_GPB, 0, 1},

	(struct reg_info){"%xmm1", REGCLASS_XMM, 1, 0},
	(struct reg_info){"%xmm2", REGCLASS_XMM, 2, 0},
	(struct reg_info){"%xmm3", REGCLASS_XMM, 3, 0},
	(struct reg_info){"%xmm4", REGCLASS_XMM, 4, 0},
	(struct reg_info){"%xmm5", REGCLASS_XMM, 5, 0},

	(struct reg_info){"%al", REGCLASS_GPB, 0, 0},
	(struct reg_info){"%rax", REGCLASS_GP64,0, 0},
	(struct reg_info){"%xmm0", REGCLASS_XMM, 0, 0},

	(struct reg_info){"%r9b", REGCLASS_GPB, 1, 1},
	(struct reg_info){"%r9", REGCLASS_GP64,1, 1},
	(struct reg_info){"%xmm9", REGCLASS_XMM, 1, 1},

	(struct reg_info){"%rbp", REGCLASS_GP64, 5, 0},
	// special case, only relative addressing, encode mod not rm
	/*
	  if (base == RIP) {
	  mod = 0b00;
	  rm  = 0b101;
	  emit_modrm(mod, reg, rm);
	  emit_disp32(sym_relocation);
	  }
	 */
	(struct reg_info){"%rip", REGCLASS_RIP, 0, 0},
};

static const size_t reg_count =
	sizeof(regs) / sizeof(regs[0]);


static struct reg_info* get_reg(char* reg)
{
	if (!reg) { return NULL; }
	for(size_t i = 0; i < reg_count; i++) {
		if (strcmp(reg, regs[i].name) == 0) {
			return &regs[i];
		}
	}
	return NULL;
}

struct macro_offset* Macro_Offset(char* name, uint64_t offset)
{
	struct macro_offset* mo = (struct macro_offset*)malloc(sizeof(struct macro_offset));
	Entry(&mo->entry, name, 0);
	mo->offset = offset;
	mo->entry.type = ENTRY_OFFSET;
	return mo;

}

struct data_seg* make_dbl_data_seg(double val)
{
	struct data_seg* ds = (struct data_seg*)malloc(sizeof(struct data_seg));
	ds->type = DS_D;
	ds->size = sizeof(double);
	ds->u.d = val;
	return ds;
}

struct data_seg* make_quad_data_seg(int64_t val)
{
	struct data_seg* ds = (struct data_seg*)malloc(sizeof(struct data_seg));
	ds->type = DS_I;
	ds->size = sizeof(int64_t);
	ds->u.i = val;
	return ds;
}

struct operand* make_mem_operand(char* base, char* index, struct mem_info* disp, int scale)
{
	struct operand* op = (struct operand*)malloc(sizeof(struct operand));
	op->type = OP_TYPE_MEM;
	op->u.mem.disp = 0;
	if (disp && disp->disp) {
		op->u.mem.disp = (int32_t)disp->disp;
	}
	op->u.mem.scale = (uint8_t)scale;
	op->u.mem.base_reg = MEM_NO_REG;
	op->u.mem.index_reg = MEM_NO_REG;
	if (base) {
		struct reg_info* base_info = get_reg(base);
		// %rip stays MEM_NO_REG, encoded as RIP-relative
		if (base_info->cls != REGCLASS_RIP) {
			op->u.mem.base_reg = (base_info->id & 7) | (base_info->ext << 3);
		}
	}
	if (index) {
		struct reg_info* index_info = get_reg(index);
		op->u.mem.index_reg = (index_info->id & 7) | (index_info->ext << 3);
	}
	op->u.mem.reloc = 0;
	if (disp && disp->reloc) {
		op->u.mem.reloc = disp->reloc;
	}
	op->next = NULL;
	return op;
}

struct operand* make_reg_operand(char* reg)
{
	struct operand* op = (struct operand*)malloc(sizeof(struct operand));
	op->type = OP_TYPE_REG;
	struct reg_info* reg_info = get_reg(reg);
	memcpy(&op->u.reg, reg_info, sizeof(struct reg_info));
	op->next = NULL;
	return op;

}

struct operand* make_imm_operand(int value)
{
	struct operand* op = (struct operand*)malloc(sizeof(struct operand));
	op->type = OP_TYPE_IMM;
	op->u.imm.val = value;
	op->next = NULL;
	return op;
}
