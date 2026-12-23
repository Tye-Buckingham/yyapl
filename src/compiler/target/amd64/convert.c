/*
 * @file convert.c
 * @brief Convert TAC operands (pseudo registers, stack and
 * static variables, literals) into amd64 operands.
 */
#include "internal.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int get_mem_offset(const char *input, char **out_str)
{
	if (!input || !out_str) return 0;

	// move to +..
	const char *plus = strchr(input, '+');
	if (!plus) {
		*out_str = strdup(input);
		return 0;
	}

	// set output str to ..+
	size_t len = plus - input;
	*out_str = (char *)malloc(len + 1);
	if (!*out_str) return 0;
	strncpy(*out_str, input, len);
	(*out_str)[len] = '\0';

	// get type after the +
	int mult = 0;
	if (strstr(plus, "byte"))
		mult = 1;
	else if (strstr(plus, "int"))
		mult = 8;
	else
		mult = 16;

	// consume type after +
	const char *p = plus + 1;
	if (!(*p)) return -1;

	if (!isdigit((unsigned char)*p)) return -2;

	while (*p && !isdigit((unsigned char)*p)) p++;

	// return number after type
	int val = atoi(p) * mult;

	return val;
}

static int get_mem_reg_offset(const char *input, char **out_str)
{
	if (!input || !out_str) return 0;
	const char *plus = strchr(input, '+');
	if (!plus) {
		return 0;
	}
	int mult = 0;
	if (strstr(plus, "byte"))
		mult = 1;
	else if (strstr(plus, "int"))
		mult = 8;
	else if (strstr(plus, "real"))
		mult = 16;
	else
		return 0;

	plus = plus + 1;
	const char* end = plus + strlen(plus);
	*out_str = strndup(plus+1, (end - plus - 1));
	return mult;
}

static int is_on_stack(const char* name, struct tac_func* tf)
{
	struct tac* t = tf->stack->declares;
	while (t) {
		if (strcmp(t->l, name) == 0) {
			return 1;
		}
		t = t->next;
	}

	return 0;
}

/**
 * @brief Convert a TAC register into a target register.
 * Converts temp, arg, and param registers, literals,
 * stack values and reserved values.
 *
 * @param reg l or r operand of a tac operation.
 *
 * @return Target register name.
 */
static char* convert_reg(char* reg, struct tac_func* tf)
{

	enum reg_kind rk;
	char* sub = NULL;
	char* temp = NULL;
	char* stripped_reg = NULL;

	if (strcmp(reg, "(null)") == 0) {
		return reg;
	}

	char* reg_offset = NULL;
	int mult = get_mem_reg_offset(reg, &reg_offset);
	if (reg_offset) {
		reg_offset = convert_reg(reg_offset, tf);
	}
	int offset = get_mem_offset(reg, &stripped_reg);
	char* cmp = stripped_reg;

	if (strncmp(reg, "int_", strlen("int_")) == 0) {
		cmp += strlen("int_");
		rk = REG_INT;
	}
	else if (strncmp(reg, "byte_", strlen("byte_")) == 0) {
	        cmp += strlen("byte_");
		rk = REG_BYTE;
	}
	else if (strncmp(reg, "real_", strlen("real_")) == 0) {
		cmp += strlen("real_");
		rk = REG_REAL;
	}
	else if (strncmp(reg, "fn_", strlen("fn_")) == 0) {
		cmp += strlen("fn_");
		rk = REG_INT;
	}
	else {
		rk = NOT_REG;
	}

	char ret_reg[16] = { 0 };
	char exit_reg[16] = { 0 };

	snprintf(ret_reg, 16, "%%tr%d", get_ret_reg());
	snprintf(exit_reg, 16, "%%tr%d", get_exit_reg());

	if (strcmp(cmp, "__exit__") == 0) {}
	else if (strstr(cmp, ret_reg)) {
		free(reg);
		reg = amd64_get_ret_register(rk);
	}
	else if (strstr(cmp, exit_reg)) {
		free(reg);
		reg = amd64_get_exit_register(rk);
	}
	else if ((sub = strstr(cmp, "(%ar"))) {
		temp = reg;
		reg = amd64_get_arg_register(sub + strlen("%ar"), rk);
		free(temp);
		temp = strdup(reg);
		if (offset >= 0) {
			tac_printf(&reg, "%d(%s)", offset, temp);
		} else {
			tac_printf(&reg, "(%s, %s, %d)", temp, reg_offset, mult);
		}
		free(temp);
	}
	else if ((sub = strstr(cmp, "%ar"))) {
		temp = reg;
		reg = amd64_get_arg_register(sub + strlen("%ar"), rk);
		free(temp);
	}
	else if ((sub = strstr(cmp, "%pr"))) {
		temp = reg;
		reg = amd64_get_param_register(sub + strlen("%pr"), rk);
		free(temp);
	}
	else if ((sub = strstr(cmp, "%tr")))
	{
		temp = reg;
		reg = amd64_get_temp_register(sub + strlen("%tr"), rk);
		free(temp);
	}
	else if ((sub = strstr(cmp, "$x")))
	{
		temp = strdup(reg);
		tac_printf(&reg, "_double_%s", &temp[strlen("$x")]);
		free(temp);
	}
	else if (cmp[0] == '$') {}
	else if (strcmp(cmp, "errno") == 0) { }
	else if (strcmp(cmp, "") == 0) { }
	// for now functions don't need mem mapping
	// so must be variable if has been mapped
	else if (is_on_stack(stripped_reg, tf) &&
		strcmp(tf->name, "global") != 0) {
		temp = strdup(stripped_reg);
		if (offset == 0) {
			tac_printf(&reg, "%s(%%rbp)", temp);
		} else if (offset > 0) {
			tac_printf(&reg, "%s+%d(%%rbp)", temp, offset);
		} else {
			tac_printf(&reg, "%s(%%rbp, %s, %d)", temp, reg_offset, mult);
		}
		free(temp);
	}
	// TODO: maybe use tf->stack, or ar least be more explicit
	// about static/global and stack/local
	else if (is_on_stack(stripped_reg, tf) &&
		strcmp(tf->name, "global") == 0) {
		temp = strdup(stripped_reg);
		if (offset == 0) {
			tac_printf(&reg, "%s(%%rip)", temp);
		} else if (offset > 0) {
			tac_printf(&reg, "%s+%d(%%rip)", temp, offset);
		} else {
			tac_printf(&reg, "%s(%%rip, %s, %d)", temp, reg_offset, mult);
		}
		free(temp);
	}

	free(stripped_reg);

	return reg;
}

static int should_convert_reg(struct tac* t)
{

	// no need to modify debug
	if (strcmp(t->op, "dbg") == 0) {
	}
	else if (strcmp(t->op, "rep") == 0) {
	}
	else if (strcmp(t->op, "add_stack") == 0) {
	}
	else if (strcmp(t->op, "sub_stack") == 0) {
	}
	// jumps and labels are unique, used as-is
	else if (strcmp(t->op, "L") == 0) {
	}
	else if (strcmp(t->op, "je") == 0) {
	}
	else if (strcmp(t->op, "jne") == 0) {
	}
	else if (strcmp(t->op, "jmp") == 0) {
	}
	// builtins will be ignored here
	else if ((strcmp(t->l, "__exit__") == 0) ||
		 (strcmp(t->l, "__real2int__") == 0)) {
	}
	// for now functions are unique so are called as-is
	else if (strcmp(t->op, "call") == 0) {
	}
	else {
		return 1;
	}

	return 0;
}

/**
 * @brief Convert TAC operations where required.
 * Jumps and calls don't need changing.
 *
 * @param tp TAC code to be given target operands.
 */
void amd64_convert_regs(struct tac** tp, struct tac_func* lowest, struct tac_func* global)
{
	if (!(*tp)) {
		return;
	}

	struct tac* t = *tp;
	if (should_convert_reg(t)) {
		struct tac_func* tf = global;
		char* temp = strdup(t->l);
		t->l = convert_reg(t->l, lowest);
		// try local first
		if (strcmp(t->l, temp) != 0) {
			// resort to global
			t->l = convert_reg(t->l, tf);
		}
		free(temp);

		temp = strdup(t->r);
		t->r = convert_reg(t->r, lowest);
		// try local first
		if (strcmp(t->r, temp) != 0) {
			// resort to global
			t->r = convert_reg(t->r, tf);
		}
		free(temp);
	}

	amd64_convert_regs(&(*tp)->next, lowest, global);

	return;

}
