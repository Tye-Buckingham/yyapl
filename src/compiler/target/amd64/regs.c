/*
 * @file regs.c
 * @brief amd64 register model: register tables, classification,
 * and mapping TAC register numbers to amd64 registers.
 */
#include "internal.h"

#include <stdlib.h>
#include <string.h>

static const int num_of_regs = 5;

/* normal use registers and their byte/float variants,
 * ax is reserved for rets and r9 for scratch
 */
static const char* int_registers[5]  = { "%rdi", "%rsi", "%rdx", "%rcx", "%r8" };
static const char* byte_registers[5] = { "%dil", "%sil", "%dl", "%cl", "%r8b" };
static const char* real_registers[5] = { "%xmm1", "%xmm2", "%xmm3", "%xmm4", "%xmm5" };

int amd64_is_byte_reg(const char* l, const char* r)
{
	// should only ever be same type instructions
	// but just in case return the smallest
	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(byte_registers[i], l) == 0 ||
		    strcmp(byte_registers[i], r) == 0) {
			return 1;
		}
	}
	// special case registers
	if (strcmp("%al", l) == 0 || strcmp("%r9b", l) == 0 ||
	    strcmp("%al", r) == 0 || strcmp("%r9b", r) == 0) {
		return 1;
	}
	return 0;
}

int amd64_is_int_reg(const char* l, const char* r)
{
	// should only ever be same type instructions
	// but just in case return the smallest
	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(int_registers[i], l) == 0 ||
		    strcmp(int_registers[i], r) == 0) {
			return 1;
		}
	}
	// special case registers
	if (strcmp("%rax", l) == 0 || strcmp("%r9", l) == 0 ||
	    strcmp("%rax", r) == 0 || strcmp("%r9", r) == 0) {
		return 1;
	}
	return 0;
}

int amd64_is_real_reg(const char* l, const char* r)
{
	// should only ever be same type instructions
	// but just in case return the smallest
	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(real_registers[i], l) == 0 ||
		    strcmp(real_registers[i], r) == 0) {
			return 1;
		}
	}
	// special case registers
	if (strcmp("%xmm0", l) == 0 || strcmp("%xmm9", l) == 0 ||
	    strcmp("%xmm0", r) == 0 || strcmp("%xmm9", r) == 0) {
		return 1;
	}
	return 0;
}

/**
 *
 * @brief Return the temporary register name that maps to the
 * tac register number. This does not guarantee the register
 * is not already in use. If more are needed than available
 * a spill_ variable will be added to the stack.
 *
 * @param n Number appended to the l or r operand with the
 * type_\%tr prefix removed.
 * @param rk Determines which variant of the register will
 * be returned.
 *
 * @return Temporary register used for teh given type.
 */
char* amd64_get_temp_register(const char* n, enum reg_kind rk)
{
	int num = atoi(n);
	if (num < num_of_regs) {
		switch (rk) {
		case REG_BYTE:
			return strdup(byte_registers[num]);
		case REG_REAL:
		        return strdup(real_registers[num]);
		default:
		        return strdup(int_registers[num]);
		}
	}
	char* res = NULL;
	tac_printf(&res, "%%spillt_%d", num);

	return res;
}

/**
 *
 * @brief Return the argument register name that maps to the
 * tac register number. These map to the paramter register
 * from the caller. If more than available are used then
 * values are pushed on the stack.
 *
 * @param n Number appended to the l or r operand with the
 * type_\%ar prefix removed.
 * @param rk Determines which variant of the register will
 * be returned.
 *
 * @return Argument register used for the given type.
 */
char* amd64_get_arg_register(const char* n, enum reg_kind rk)
{
	int num = atoi(n);
	if (num < num_of_regs) {
		switch (rk) {
		case REG_BYTE:
			return strdup(byte_registers[num]);
		case REG_REAL:
			return strdup(real_registers[num]);
		default:
			return strdup(int_registers[num]);
		}
	}
	char* res = NULL;
	tac_printf(&res, "%%spillar_%d", abs(num-num_of_regs));

	return res;
}

/**
 *
 * @brief Return the parameter register name that maps to the
 * tac register number. These map to the argument register
 * of the callee. If more than available are used then
 * values are pushed on the stack.
 *
 * @param n Number appended to the l or r operand with the
 * type_\%ar prefix removed.
 * @param rk Determines which variant of the register will
 * be returned.
 *
 * @return Parameter register used for the given type.
 */
char* amd64_get_param_register(const char* n, enum reg_kind rk)
{
	int num = atoi(n);
	if (num < num_of_regs) {
		switch (rk) {
		case REG_BYTE:
			return strdup(byte_registers[num]);
		case REG_REAL:
			return strdup(real_registers[num]);
		default:
			return strdup(int_registers[num]);
		}
	}
	char* res = NULL;
	tac_printf(&res, "%%spillpr_%d", abs(num-num_of_regs));

	return res;
}

/**
 *
 * @brief Returns the return register (ax) for the given
 * type e.g., rax for 64-bit.
 *
 * @param rk Determines which variant of the register will
 * be returned.
 *
 * @return Functon return register used for the given type.
 */
char* amd64_get_ret_register(enum reg_kind rk)
{
	static const char* ret_regs[] = {
		[REG_BYTE] = "%al",
		[REG_INT]  = "%rax",
		[REG_REAL] = "%xmm0",
		[REG_FN]   = "%rax",
	};
	switch (rk) {
	case NOT_REG:
		return strdup(ret_regs[REG_INT]);
	default:
		return strdup(ret_regs[rk]);
	}
}

/**
 *
 * @brief Returns the register used for the syscall's exit.
 *
 * @param rk Determines which variant of the register will
 * be returned.
 *
 * @return syscall's argument register used for the given type.
 */
char* amd64_get_exit_register(enum reg_kind rk)
{
	switch (rk) {
	case REG_BYTE:
		return strdup("%dil");
	default:
		return strdup("%rdi");
	}
}

/**
 * @brief Given a real register e.g., %rax, provide
 * the appropriate type scratch. Useful in xhcg.
 *
 * @param reg Real register name.
 *
 * @return Matching scratch register type.
 */
char* amd64_get_matching_scratch(const char* reg)
{
	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(reg, int_registers[i]) == 0) {
			return strdup("%r9");
		}
		else if (strcmp(reg, byte_registers[i]) == 0) {
			return strdup("%r9b");
		}
		else if (strcmp(reg, real_registers[i]) == 0) {
			return strdup("%xmm9");
		}
	}
	return strdup("%r9");

}

/**
 * @brief Return a variant of the reserved scratch register.
 *
 * @param reg Left or right operand to be moved into the scratch.
 *
 * @return Variant of r9 for the type of @reg.
 */
char* amd64_get_scratch_register(const char* reg)
{
	static const char* scratches[4] = { "%r9b", "%r9", "%xmm9" };
	enum reg_kind rk = NOT_REG;
	if (strncmp(reg, "int_", strlen("int_")) == 0) {
		rk = REG_INT;
	}
	else if (strncmp(reg, "byte_", strlen("byte_")) == 0) {
		rk = REG_BYTE;
	}
	else if (strncmp(reg, "real_", strlen("real_")) == 0) {
		rk = REG_REAL;
	}
	else {
		rk = REG_INT;
	}

	switch (rk) {
	case NOT_REG:
		return strdup(scratches[REG_INT]);
	default:
		return strdup(scratches[rk]);
	}
}
