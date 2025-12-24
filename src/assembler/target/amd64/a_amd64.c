#include "a_amd64.h"

#include <string.h>
#include <stdlib.h>

#include "instruction.h"
#include "hash_table.h"
#include "operand.h"

static struct instruction instruction_table[] = {
	{ "movb",    {0x40}, 1, 0x8A, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_REG},    1, NULL, {{0}, 0}, NULL },
	{ "movb",    {0x40}, 1, 0x88, 2, {OP_TYPE_REG, OP_TYPE_REG | OP_TYPE_MEM},    1, NULL, {{0}, 0}, NULL },
	{ "movb",    {0x40}, 1, 0xC6, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_IMM_8},  1, NULL, {{0}, 0}, NULL },

	// TODO: but in return (rdi <-> rax) instr if below (and below that) are swapped
	{ "movq",    {0x48}, 1, 0x89, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_REG},    1, NULL, {{0}, 0}, NULL },
	{ "movq",    {0x48}, 1, 0x8B, 2, {OP_TYPE_REG, OP_TYPE_REG | OP_TYPE_MEM},    1, NULL, {{0}, 0}, NULL },
	{ "movq",    {0x48}, 1, 0xC7, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_IMM_32}, 1, NULL, {{0}, 0}, NULL },

	{ "movsd",    {0xF2, 0x0F}, 2, 0x10, 2, {OP_TYPE_REG, OP_TYPE_REG | OP_TYPE_MEM},    1, NULL, {{0}, 0}, NULL },
	{ "movsd",    {0xF2, 0x0F}, 2, 0x11, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_REG},    1, NULL, {{0}, 0}, NULL },

	{ "enter",   {0},    0, 0xC8, 2, {OP_TYPE_IMM_8, OP_TYPE_IMM_16},             0, NULL, {{0}, 0}, NULL },
	{ "syscall", {0x0F}, 1, 0x05, 0, {},                                          0, NULL, {{0}, 0}, NULL },
};

static const size_t instruction_table_count =
	sizeof(instruction_table) / sizeof(instruction_table[0]);

static uint8_t prefixes(uint8_t bytes[3], struct instruction* in)
{
	for(uint8_t i = 0; i < in->prefix_count; i++) {
		bytes[i] = in->prefixes[i];
	}
	return in->prefix_count;
}

static uint8_t opcode(uint8_t bytes[1], struct instruction* in)
{
	if (in->opcode) {
		bytes[0] = in->opcode;
		return 1;
	}
	return 0;
}

static uint8_t modrm(uint8_t bytes[1], struct instruction* in)
{
	bytes[0] = in->has_modrm;
	return 0;
}

/* static uint8_t reg(uint8_t bytes[1], struct reg_info* dest, struct reg_info* src) */
/* { */
/* 	if (dest && src) { */
/* 		bytes[0] = (3 << 6) | ((src->u.reg.id & 7) << 3) | (dst->u.reg.id & 7); */
/* 		return 1; */
/* 	} */
/* 	return 0; */
/* } */

static uint8_t imm8(uint8_t* bytes, uint8_t val)
{
	bytes[0] = val & 0xFF;
	return 1;
}

static uint8_t imm16(uint8_t* bytes, uint16_t val)
{
	bytes[0] = val & 0xFF;
	bytes[1] = (val >> 8) & 0xFF;
	return 2;
}

static uint8_t imm32(uint8_t* bytes, uint32_t val)
{
	bytes[0] = val & 0xFF;
	bytes[1] = (val >> 8) & 0xFF;
	bytes[2] = (val >> 16) & 0xFF;
	bytes[3] = (val >> 24) & 0xFF;
	return 4;
}

static uint8_t imm64(uint8_t* bytes, uint64_t val)
{
	for (int i = 0; i < 8; i++)
		bytes[i] = (val >> (8 * i)) & 0xFF;
	return 8;
}

static uint8_t imm(uint8_t* bytes, struct imm_info* imm, enum operand_type type)
{
	switch (type) {
	case OP_TYPE_IMM_8:
		return imm8(bytes, (uint8_t)imm->val);

	case OP_TYPE_IMM_16:
		return imm16(bytes, (uint16_t)imm->val);

	case OP_TYPE_IMM_32:
		return imm32(bytes, (uint32_t)imm->val);

	case OP_TYPE_IMM_64:
		return imm64(bytes, (uint64_t)imm->val);

	}
    return 0;
}

static uint8_t sib(uint8_t* byte, struct mem_info* mem)
{
	/* [ S (2 bits) | I (3 bits) | B (3 bits) ] */
	uint8_t s_shift = 6;
	uint8_t i_shift = 3;
	uint8_t b_shift = 0;
	uint8_t s_mask = 0b11000000;
	uint8_t i_mask = 0b00111000;
	uint8_t b_mask = 0b00000111;

	if (!mem->scale && !mem->base_reg && !mem->index_reg) {
		return 0;
	}

	if (mem->scale == 1) {
		*byte = (*byte & ~s_mask) | (0b00 << s_shift);
	}
	else if (mem->scale == 2) {
		*byte = (*byte & ~s_mask) | (0b01 << s_shift);
	}
	else if (mem->scale == 4) {
		*byte = (*byte & ~s_mask) | (0b10 << s_shift);
	}
	else if (mem->scale == 8) {
		*byte = (*byte & ~s_mask) | (0b11 << s_shift);
	}

	if (mem->base_reg) {
		*byte = (*byte & ~i_mask) | (mem->base_reg << i_shift);
	}
	if (mem->index_reg) {
		*byte = (*byte & ~b_mask) | (mem->index_reg << b_shift);
	}

	return 1;
}

static uint8_t mem_rm(struct mem_info* mem)
{
	if (!mem->base_reg) {
		return 0b101;
	}
	return mem->base_reg & 0x7;
}

static uint8_t mem_mod(struct mem_info* mem)
{
	if (!mem->disp) {
		return 0b00;
	}
	else if (mem->disp >= -128 && mem->disp <= 127) {
		return 0b01;
	}
	else {
		return 0b10;
	}
}

static void update_reloc_offset(struct mem_info* mi, uint8_t offset)
{
	if (!mi->reloc) {
		printf("NO RELOC\n");
		return;
	}
	printf("SETTING OFFSET %d for %s (%p)\n", offset, mi->reloc->entry.name, mi->reloc);
	mi->reloc->offset = offset;
	return;
}

static uint8_t handle_disp(uint8_t mod, uint8_t rm_field, uint8_t* bytes, int32_t disp)
{
	uint8_t len = 0;
	if (mod == 0 && rm_field == 5) {
		len = imm32(bytes, disp);
	}
	else if (mod == 1) {
		bytes[0] = (int8_t)disp;
		len = 1;
	}
	else if (mod == 2) {
		len = imm32(bytes, disp);
	}
	return len;
}

static uint8_t operands(uint8_t* bytes, uint64_t LC, struct instruction* in)
{
	if (in->operand_count == 2) {
		uint8_t mod = 0;
		uint8_t reg_field = 0;
		uint8_t rm_field = 0;
		uint8_t len = 0;
		// dest, src
		if (in->operands->type == OP_TYPE_MEM && in->operands->next->type == OP_TYPE_REG) {
			struct reg_info* src = &in->operands->next->u.reg;
			struct mem_info* dst = &in->operands->u.mem;
			mod = mem_mod(dst);
			reg_field = src->id;
			rm_field = mem_rm(dst);
			// [ m -> r | reg (src) | dst mode ]
			bytes[len++] = (mod << 6) | (reg_field << 3) | rm_field;
			// [ address encoded after ]
			update_reloc_offset(dst, LC+len);
			len += handle_disp(mod, rm_field, &bytes[len], dst->disp);
			return len;
		} else if (in->operands->type == OP_TYPE_REG && in->operands->next->type == OP_TYPE_MEM) {
			struct mem_info* src = &in->operands->next->u.mem;
			struct reg_info* dst = &in->operands->u.reg;
			mod = mem_mod(src);
			reg_field = dst->id;
			rm_field = mem_rm(src);
			bytes[len++] = (mod << 6) | (reg_field << 3) | rm_field;
			update_reloc_offset(src, LC+len);
			len += handle_disp(mod, rm_field, &bytes[len], src->disp);
			return len;
		}
		else if (in->operands->type == OP_TYPE_REG && in->operands->next->type == OP_TYPE_REG) {
			struct reg_info* dst = &in->operands->u.reg;
			struct reg_info* src = &in->operands->next->u.reg;
			// both dst and src encoded in mod/rm
			*bytes = (3 << 6) | (src->id << 3) | dst->id;
			return 1;
		}
		else if (in->operands->type == OP_TYPE_MEM) {
			struct mem_info* dst = &in->operands->u.mem;
			struct operand* src = in->operands->next;
			mod = mem_mod(dst);
			rm_field = mem_rm(dst);
			// dest offset then imm
			bytes[len++] = (mod << 6) | (0 << 3) | rm_field;
			update_reloc_offset(dst, LC+len);
			len += handle_disp(mod, rm_field, &bytes[len], dst->disp);
			len += imm(&bytes[len], &src->u.imm, src->type);
			return len;
		}
		else if (in->operands->type == OP_TYPE_REG) {
			struct reg_info* dst = &in->operands->u.reg;
			struct operand* src = in->operands->next;
			bytes[len++] = (3 << 6) | (0 << 3) | dst->id;
			// dest reg then imm
			len += imm(&bytes[len], &src->u.imm, src->type);
			return len;
		}
		else {
			struct operand* dst = in->operands;
			struct operand* src = in->operands->next;
			len += imm(&bytes[len], &dst->u.imm, dst->type);
			len += imm(&bytes[len], &src->u.imm, src->type);
			return len;
		}
	}

	return 0;
}

static void amend_operand_imm(struct instruction* in)
{

	int i = 0;
	struct operand* ops = in->operands;
	while (ops) {
		if (ops->type == OP_TYPE_IMM) {
			ops->type = in->operand_types[i];
		}
		i++;
		ops = ops->next;
	}
	return;
}

static void assemble_instruction(struct instruction* in, uint64_t* LC)
{
	struct assembled* out = &in->assembled;
	amend_operand_imm(in);
	out->length += prefixes(&out->bytes[out->length], in);
	out->length += opcode(&out->bytes[out->length], in);
	out->length += modrm(&out->bytes[out->length], in);
	out->length += operands(&out->bytes[out->length], *LC+out->length, in);

	*LC += out->length;
	return;
}

struct instruction* amd64_get_complete_instruction(
	char* mnemonic,
	const struct operand* op_list,
	uint64_t* LC)
{
	struct instruction temp = { mnemonic, {0}, 0, 0, 0, {0}, 0, NULL, {{0}, 0}, NULL };

	struct operand* ops = op_list;
	while (ops) {
		temp.operand_types[temp.operand_count++] = ops->type;
		ops = ops->next;
	}

	struct instruction* res = Instruction();
	for (size_t i = 0; i < instruction_table_count; i++) {
		if (instruction_compare(&temp, &instruction_table[i]) == 0) {
			memcpy(res, &instruction_table[i], sizeof(struct instruction));
			res->operands = op_list;
			assemble_instruction(res, LC);

			return res;
		}
	}
	res->opcode = 0;
	return res;
}
