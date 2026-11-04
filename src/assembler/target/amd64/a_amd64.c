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

	{ "movsd",   {0xF2, 0x0F}, 2, 0x10, 2, {OP_TYPE_REG, OP_TYPE_REG | OP_TYPE_MEM},    1, NULL, {{0}, 0}, NULL },
	{ "movsd",   {0xF2, 0x0F}, 2, 0x11, 2, {OP_TYPE_REG | OP_TYPE_MEM, OP_TYPE_REG},    1, NULL, {{0}, 0}, NULL },

	{ "enter",   {0},    0, 0xC8, 2, {OP_TYPE_IMM_8, OP_TYPE_IMM_16},             0, NULL, {{0}, 0}, NULL },
	{ "syscall", {0x0F}, 1, 0x05, 0, {},                                          0, NULL, {{0}, 0}, NULL },
};

static const size_t instruction_table_count =
	sizeof(instruction_table) / sizeof(instruction_table[0]);

#define REX_B 0x1
#define REX_X 0x2
#define REX_R 0x4

static uint8_t is_legacy_prefix(uint8_t p)
{
	return p == 0x66 || p == 0x67 || p == 0xF0 || p == 0xF2 || p == 0xF3;
}

/* REX must directly precede the opcode (after legacy prefixes, before 0x0F) */
static uint8_t prefixes(uint8_t* bytes, struct instruction* in, uint8_t rex)
{
	uint8_t len = 0;
	uint8_t rex_done = !rex;
	for (uint8_t i = 0; i < in->prefix_count; i++) {
		uint8_t p = in->prefixes[i];
		if ((p & 0xF0) == 0x40) {
			p |= rex;
			rex_done = 1;
		}
		else if (!rex_done && !is_legacy_prefix(p)) {
			bytes[len++] = 0x40 | rex;
			rex_done = 1;
		}
		bytes[len++] = p;
	}
	if (!rex_done) {
		bytes[len++] = 0x40 | rex;
	}
	return len;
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

	default:
		break;
	}
    return 0;
}

static uint8_t sib(uint8_t* bytes, struct mem_info* mem)
{
	/* [ scale (2 bits) | index (3 bits) | base (3 bits) ] */
	uint8_t ss = 0;
	switch (mem->scale) {
	case 2: ss = 0b01; break;
	case 4: ss = 0b10; break;
	case 8: ss = 0b11; break;
	default: ss = 0b00; break;
	}
	// index 100 = no index, base 101 with mod 00 = disp32 and no base
	uint8_t index = mem->index_reg == MEM_NO_REG ? 0b100 : (mem->index_reg & 7);
	uint8_t base = mem->base_reg == MEM_NO_REG ? 0b101 : (mem->base_reg & 7);
	bytes[0] = (ss << 6) | (index << 3) | base;
	return 1;
}

static uint8_t mem_rex(struct mem_info* mem)
{
	uint8_t rex = 0;
	if (mem->index_reg != MEM_NO_REG && (mem->index_reg & 8)) {
		rex |= REX_X;
	}
	if (mem->base_reg != MEM_NO_REG && (mem->base_reg & 8)) {
		rex |= REX_B;
	}
	return rex;
}

static uint8_t mem_mod(struct mem_info* mem)
{
	if (mem->base_reg == MEM_NO_REG) {
		return 0b00;
	}
	// rbp/r13 have no mod 00 form, they need an explicit disp8 of 0
	if (!mem->disp && (mem->base_reg & 7) != 0b101) {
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

/* ModRM (+ SIB) + displacement for a memory operand */
static uint8_t encode_mem(uint8_t* bytes, uint64_t LC, uint8_t reg_field, struct mem_info* mem)
{
	uint8_t len = 0;
	reg_field &= 7;

	// no base and no index: RIP-relative, [ 00 | reg | 101 ] disp32
	if (mem->base_reg == MEM_NO_REG && mem->index_reg == MEM_NO_REG) {
		bytes[len++] = (0b00 << 6) | (reg_field << 3) | 0b101;
		update_reloc_offset(mem, LC+len);
		len += imm32(&bytes[len], mem->disp);
		return len;
	}

	uint8_t mod = mem_mod(mem);
	// rm 100 means a SIB byte follows; rsp/r12 as base can only be encoded this way
	uint8_t need_sib = mem->index_reg != MEM_NO_REG
		|| mem->base_reg == MEM_NO_REG
		|| (mem->base_reg & 7) == 0b100;
	uint8_t rm_field = need_sib ? 0b100 : (mem->base_reg & 7);

	bytes[len++] = (mod << 6) | (reg_field << 3) | rm_field;
	if (need_sib) {
		len += sib(&bytes[len], mem);
	}
	// [ address encoded after ]
	update_reloc_offset(mem, LC+len);
	if (mod == 0b01) {
		bytes[len++] = (int8_t)mem->disp;
	}
	else if (mod == 0b10 || mem->base_reg == MEM_NO_REG) {
		len += imm32(&bytes[len], mem->disp);
	}
	return len;
}

static uint8_t reg_rex(struct reg_info* reg, uint8_t bit)
{
	return reg->ext ? bit : 0;
}

/* mirrors the operand forms handled in operands() */
static uint8_t operands_rex(struct instruction* in)
{
	if (in->operand_count != 2) {
		return 0;
	}
	struct operand* dst = in->operands;
	struct operand* src = in->operands->next;
	if (dst->type == OP_TYPE_MEM && src->type == OP_TYPE_REG) {
		return reg_rex(&src->u.reg, REX_R) | mem_rex(&dst->u.mem);
	}
	else if (dst->type == OP_TYPE_REG && src->type == OP_TYPE_MEM) {
		return reg_rex(&dst->u.reg, REX_R) | mem_rex(&src->u.mem);
	}
	else if (dst->type == OP_TYPE_REG && src->type == OP_TYPE_REG) {
		return reg_rex(&src->u.reg, REX_R) | reg_rex(&dst->u.reg, REX_B);
	}
	else if (dst->type == OP_TYPE_MEM) {
		return mem_rex(&dst->u.mem);
	}
	else if (dst->type == OP_TYPE_REG) {
		return reg_rex(&dst->u.reg, REX_B);
	}
	return 0;
}

static uint8_t operands(uint8_t* bytes, uint64_t LC, struct instruction* in)
{
	if (in->operand_count == 2) {
		uint8_t len = 0;
		// dest, src
		if (in->operands->type == OP_TYPE_MEM && in->operands->next->type == OP_TYPE_REG) {
			struct reg_info* src = &in->operands->next->u.reg;
			struct mem_info* dst = &in->operands->u.mem;
			// [ m -> r | reg (src) | dst mode ]
			return encode_mem(bytes, LC, src->id, dst);
		} else if (in->operands->type == OP_TYPE_REG && in->operands->next->type == OP_TYPE_MEM) {
			struct mem_info* src = &in->operands->next->u.mem;
			struct reg_info* dst = &in->operands->u.reg;
			return encode_mem(bytes, LC, dst->id, src);
		}
		else if (in->operands->type == OP_TYPE_REG && in->operands->next->type == OP_TYPE_REG) {
			struct reg_info* dst = &in->operands->u.reg;
			struct reg_info* src = &in->operands->next->u.reg;
			// both dst and src encoded in mod/rm
			*bytes = (3 << 6) | ((src->id & 7) << 3) | (dst->id & 7);
			return 1;
		}
		else if (in->operands->type == OP_TYPE_MEM) {
			struct mem_info* dst = &in->operands->u.mem;
			struct operand* src = in->operands->next;
			// dest offset then imm
			len += encode_mem(bytes, LC, 0, dst);
			len += imm(&bytes[len], &src->u.imm, src->type);
			return len;
		}
		else if (in->operands->type == OP_TYPE_REG) {
			struct reg_info* dst = &in->operands->u.reg;
			struct operand* src = in->operands->next;
			bytes[len++] = (3 << 6) | (0 << 3) | (dst->id & 7);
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
	out->length += prefixes(&out->bytes[out->length], in, operands_rex(in));
	out->length += opcode(&out->bytes[out->length], in);
	out->length += modrm(&out->bytes[out->length], in);
	out->length += operands(&out->bytes[out->length], *LC+out->length, in);

	*LC += out->length;
	return;
}

struct instruction* amd64_get_complete_instruction(
	char* mnemonic,
	struct operand* op_list,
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
