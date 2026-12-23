/*
 * @file amd64.c
 * @brief Converts TAC into x86_64 assembly.
 */
#include "c_amd64.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#include "tac.h"
#include "mem_manager.h"

static FILE* obj_fp; /* output .s file */

/* used to determine which register to use for type */
enum reg_kind {
	REG_BYTE,
	REG_INT,
	REG_REAL,
	REG_FN,
	NOT_REG
};

static const int num_of_regs = 5;

/* normal use registers and their byte/float variants,
 * ax is reserved for rets and r9 for scratch
 */
static const char* int_registers[5]  = { "%rdi", "%rsi", "%rdx", "%rcx", "%r8" };
static const char* byte_registers[5] = { "%dil", "%sil", "%dl", "%cl", "%r8b" };
static const char* real_registers[5] = { "%xmm1", "%xmm2", "%xmm3", "%xmm4", "%xmm5" };

extern int OPTMISE;

/**
 * @brief Returns the suffixes 'b', 'q', 'sd' depending on the
 * operands type. CPC maintains all operations be the same type
 * unless converting using a built-in.
 *
 * @param l_op Left operand from tac struct.
 * @param r_op Right operand from tac struct.
 * @param ts tac stack used to lookup types of stack variables
 * from declarations.
 *
 * @return Suffix to be appended to instruction, defaults to "q".
 */
static char* get_instruction_suffix(
	const char* l_op,
	const char* r_op,
	const struct tac_stack* ts)
{

	// strip out (%rbp), TODO: should use mem_map?
	char l_comp[256];
	char r_comp[256];
	if (strstr(l_op, "(%rbp)")) {
		size_t l_len = strlen(l_op) - strlen("(%rbp)");
		strncpy(l_comp, l_op, l_len);
		l_comp[l_len] = '\0';
	} else {
		strcpy(l_comp, l_op);
	}
	if (strstr(r_op, "(%rbp)")) {
		size_t r_len = strlen(r_op) - strlen("(%rbp)");
		strncpy(r_comp, r_op, strlen(r_op) - strlen("(%rbp)"));
		r_comp[r_len] = '\0';
	} else {
		strcpy(r_comp, r_op);
	}
	// should only ever be same type instructions
	// but just in case return the smallest
	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(byte_registers[i], l_comp) == 0||
		    strcmp(byte_registers[i], r_comp) == 0) {
			return "b";
		}
	}
	if (strcmp("%al", l_comp) == 0 || strcmp("%r9b", l_comp) == 0 ||
	    strcmp("%al", r_comp) == 0 || strcmp("%r9b", r_comp) == 0) {
		return "b";
	}

	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(int_registers[i], l_comp) == 0 ||
		    strcmp(int_registers[i], r_comp) == 0) {
			return "q";
		}
	}
	if (strcmp("%rax", l_comp) == 0 || strcmp("%r9", l_comp) == 0 ||
	    strcmp("%rax", r_comp) == 0 || strcmp("%r9", r_comp) == 0) {
		return "q";
	}

	for (int i = 0; i < num_of_regs; i++) {
		if (strcmp(real_registers[i], l_comp) == 0 ||
		    strcmp(real_registers[i], r_comp) == 0 ) {
			return "sd";
		}
	}

	if (strcmp("%xmm0", l_comp) == 0 || strcmp("%xmm9", l_comp) == 0 ||
	    strcmp("%xmm0", r_comp) == 0 || strcmp("%xmm9", r_comp) == 0) {
		return "sq";
	}

	// if not register then may be on stack
	struct tac* temp = ts->declares;
	struct tac* l_tac = NULL;
	struct tac* r_tac = NULL;

	while (temp != NULL) {
		if (strstr(l_comp, temp->l) == 0) {
			l_tac = temp;
		}
		if (strcmp(r_comp, temp->l) == 0) {
			r_tac = temp;
		}
		temp = temp->next;
	}

	if (!l_tac && !r_tac) {
		return "q";
	}

	// r operand can be a literal
	if (!r_tac) {
		if (strcmp(l_tac->r, "byte") == 0) {
			return "b";
		}
		else if (strcmp(l_tac->r, "int") == 0) {
			return "q";
		}
		else if (strcmp(l_tac->r, "real") == 0) {
			return "sd";
		}
	}

	if(l_tac && r_tac) {
		if (strcmp(l_tac->r, "byte") == 0 ||
		    strcmp(r_tac->r, "byte") == 0) {
			return "b";
		}
		else if (strcmp(l_tac->r, "int") == 0 ||
			 strcmp(r_tac->r, "int") == 0) {
			return "q";
		}
		else if (strcmp(l_tac->r, "real") == 0 ||
			 strcmp(r_tac->r, "real") == 0) {
			return "sd";
		}
	}

	if(!l_tac && r_tac) {
		perror("l operand literal");
		exit(1);
	}

	perror("Not sure we should have gotten here");
	return "q";
}

static char* suffix_from_type(const char* type)
{
	if (strstr(type, "byte") == 0) {
		return "b";
	}
	else if (strstr(type, "int") == 0) {
		return "q";
	}
	else if (strstr(type, "real") == 0) {
		return "sq";
	}
	return "q";
}

/**
 * @brief Some instructions such as mul and div
 * will be imulx and idivx for int, but mulx and divx
 * for reals.
 *
 * TODO: TO BE EXPANDED
 *
 * @param l_op Left operand
 * @param r_op Right operand
 * @param op Operation (should be * or /)
 *
 * @return Prefix or "i" or ""
 */
static char* get_instruction_prefix(const struct tac* t, const struct tac_stack* ts)
{
	char* suffix = get_instruction_suffix(t->l, t->r, ts);
	if (strcmp(suffix, "sd") == 0 &&
	    ( (strcmp(t->op, "*") == 0) || (strcmp(t->op, "/") == 0) )
		    ) {
		return "";
	}


	return "i";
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
static char* get_temp_register(const char* n, enum reg_kind rk)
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
static char* get_arg_register(const char* n, enum reg_kind rk)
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
static char* get_param_register(const char* n, enum reg_kind rk)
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
static char* get_ret_register(enum reg_kind rk)
{
	static const char* ret_regs[4] = { "%al", "%rax", "%xmm0" };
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
static char* get_exit_register(enum reg_kind rk)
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
static char* get_matching_scratch(const char* reg)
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
static char* get_scratch_register(const char* reg)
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

/**
 * @brief Determine if a operation if being performed on
 * two memory locations. In x86_64 one operand should be
 * literal or a register. If both are memory then a scratch
 * move will be needed.
 *
 * @param t TAC code, only the l and r operands are checked.
 *
 * @return 1 if memory to memory, 0 if not.
 */
static int is_mem_to_mem(struct tac* t)
{
	int l_mem = 0;
	int r_mem = 0;

	if (strstr(t->l, "%rbp") || strstr(t->l, "%rip") ||
	    (!(strstr(t->l, "%")) &&
	     !(strcmp(t->l, "(null)") == 0) &&
	     !(strstr(t->l, "$")))) {
		l_mem = 1;
	}
	if (strstr(t->r, "%rbp") || strstr(t->r, "%rip") ||
	    (!(strstr(t->r, "%")) &&
	     !(strcmp(t->r, "(null)") == 0) &&
	     !(strstr(t->r, "$")))) {
		r_mem = 1;
	}

	if (l_mem && r_mem) {
		printf("DEBUG:: %s %s %s\n", t->op, t->r, t->l);
		return 1;
	}

	return 0;
}

static int is_mem_to_mem_restricted(struct tac* t)
{
	if(strcmp(t->op, "call") == 0) {
		return 0;
	}
	else if (strstr(t->op, "je")) {
		return 0;
	}
	else if (strcmp(t->op, "jmp") == 0) {
		return 0;
	}
	else if (strstr(t->op, "L")) {
		return 0;
	}
	else if (strstr(t->op, "jne")) {
		return 0;
	}
	else if (strstr(t->op, "cdf")) {
		return 0;
	}
	else if (strstr(t->op, "rep")) {
		return 0;
	}
	else if (strcmp(t->op, "==") == 0) {
		return 0;
	}
	else if (strcmp(t->op, "=&") == 0) {
		return 0;
	}

	return 1;
}

/**
 * @brief Get the TAC struct to move one operand of a
 * mem-to-mem operation into the scratch register.
 *
 * @param t The mem-to-mem tac code.
 *
 * @return TAC move code.
 */
static struct tac* get_scratch_move(struct tac* t)
{
	struct tac* mv = Tac();
	mv->op = strdup("=");
	mv->l = get_scratch_register(t->r);
	mv->r = strdup(t->r);

	free(t->r);
	t->r = strdup(mv->l);

	return mv;
}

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
	char* end = plus + strlen(plus);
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
		reg = get_ret_register(rk);
	}
	else if (strstr(cmp, exit_reg)) {
		free(reg);
		reg = get_exit_register(rk);
	}
	else if ((sub = strstr(cmp, "(%ar"))) {
		temp = reg;
		reg = get_arg_register(sub + strlen("%ar"), rk);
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
		reg = get_arg_register(sub + strlen("%ar"), rk);
		free(temp);
	}
	else if ((sub = strstr(cmp, "%pr"))) {
		temp = reg;
		reg = get_param_register(sub + strlen("%pr"), rk);
		free(temp);
	}
	else if ((sub = strstr(cmp, "%tr")))
	{
		temp = reg;
		reg = get_temp_register(sub + strlen("%tr"), rk);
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

/**
 * @brief Convert TAC operations where required.
 * Jumps and calls don't need changing.
 *
 * @param tp TAC code to be given target operands.
 */
static void convert_regs(struct tac** tp, struct tac_func* lowest, struct tac_func* global)
{
	if (!(*tp)) {
		return;
	}

	struct tac* t = *tp;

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

	convert_regs(&(*tp)->next, lowest, global);

	return;

}

/**
 * @brief Performs some minor local optimisations
 * including removing redundant moves.
 *
 * @param t Tac linked list to be iterated over.
 */
static void peephole(struct tac* t)
{
	if (!t) {
		return;
	}

	struct tac* curr = t->next;
	struct tac* prev = t;

	while (curr) {
		if (strcmp(curr->op, "=") == 0 && strcmp(prev->op, "=") == 0) {
			char* s_curr_r = get_scratch_register(curr->r);
			char* s_prev_l = get_scratch_register(prev->l);
			// assigning to itself
			if (strcmp(curr->l, prev->l) == 0) {
				free(prev->op);
				prev->op = strdup("[=]");
			}
			// move to one, then move to another
			else if (strcmp(curr->r, prev->l) == 0 &&
				 strcmp(curr->r, s_curr_r) != 0 &&
				 strcmp(prev->l, s_prev_l) != 0) {
				free(prev->op);
				prev->op = strdup("[=]");
				free(curr->r);
				curr->r = strdup(prev->r);
			}
			free(s_curr_r);
			free(s_prev_l);


		}

		prev = curr;
		curr = curr->next;
	}

	return;
}

/**
 * @brief Converts TAC register represenations to
 * target registers, converts spill psuedo registers into
 * stack memory access and inserts scratch moves where needed.
 *
 * @param tf Current TAC function to be patched.
 */
static void backpatch(struct tac_func* tf, struct tac_func* global)
{
	struct tac* curr = NULL;
	struct tac* prev = NULL;
	struct tac* mv;
	struct spill* spill;

	if (!tf) {
		return;
	}

	curr = tf->stms;

	convert_regs(&curr, tf, global);

	// add space in reverse order with
	curr = tf->stms;
	while (curr) {
		// in use on the callee
		if (strstr(curr->r, "%spillt_")) {
			spill = (struct spill*)calloc(1, sizeof(struct spill));
			spill->spill = strdup(&curr->r[1]);
			spill->pos = -1;
			spill->next = NULL;
			stack_add_spill(tf, spill, "(%rbp)", SPILL_TEMP);
			free(curr->r);
			curr->r = strdup(spill->spill);
			spill_free(spill);
		}
		if (strstr(curr->l, "%spillt_")) {
			spill = (struct spill*)calloc(1, sizeof(struct spill));
			spill->spill = strdup(&curr->l[1]);
			spill->pos = -1;
			spill->next = NULL;
			stack_add_spill(tf, spill, "(%rbp)", SPILL_TEMP);
			free(curr->l);
			curr->l = strdup(spill->spill);
			spill_free(spill);
		}

		// using spill in callee
		if (strstr(curr->l, "%spillar_")) {
			spill = (struct spill*)calloc(1, sizeof(struct spill));
			spill->spill = strdup(&curr->l[1]);
			spill->pos = -1;
			spill->next = NULL;
			stack_add_spill(tf, spill, "(%rbp)", SPILL_ARG);
			free(curr->l);
			curr->l = strdup(spill->spill);
			spill_free(spill);
		}
		if (strstr(curr->r, "%spillar_")) {
			spill = (struct spill*)calloc(1, sizeof(struct spill));
			spill->spill = strdup(&curr->r[1]);
			spill->pos = -1;
			spill->next = NULL;
			stack_add_spill(tf, spill, "(%rbp)", SPILL_ARG);
			free(curr->r);
			curr->r = strdup(spill->spill);
			spill_free(spill);
		}

		if (strstr(curr->r, "%spillpr_")) {
			// free(t->op);
			// t->op = strdup("push");
		}

		// moving spill for call
		if (strstr(curr->l, "%spillpr_")) {
			free(curr->op);
			curr->op = strdup("push");
		}

		// called function, reset stack required
		if (strcmp(curr->op, "call") == 0) {
			// insert spills and subs before call
			// sub rsp, 32              ; 16 bytes for 2 stack args + 16 for alignment
			// mov qword [rsp+8], <val>     ; spill_1 (7th argument)
			// mov qword [rsp+16], <val>
			// insert reset after call
			// add rsp, 32
		}

		if (is_mem_to_mem(curr) && is_mem_to_mem_restricted(curr)) {
			mv = get_scratch_move(curr);
			if (prev) // TODO
				prev->next = mv;
			mv->next = curr;
		}

		prev = curr;
		curr = curr->next;
	}

	if (OPTMISE) {
		peephole(tf->stms);
	}

	backpatch(tf->next, global);

}

static void add_division(const struct tac* t, FILE* obj_fp, const char* suffix)
{
	if (strcmp(suffix, "sd") == 0) {
		char* scr = get_matching_scratch(t->l);
		fprintf(obj_fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, scr);
		fprintf(obj_fp, "\t%s%s %s, %s\n", "div",
			suffix, t->l, scr);
		free(scr);
	} else {

		fprintf(obj_fp, "\txor %%rdx, %%rdx\n");
		fprintf(obj_fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, "%rax");
		fprintf(obj_fp, "\t%s%s %s, %s\n", "xchg",
			suffix, t->l, "%rax");
		fprintf(obj_fp, "\tcqo\n");
		fprintf(obj_fp, "\t%s%s %s\n", "idiv",
			suffix, t->l);
		fprintf(obj_fp, "\t%s%s %s, %s\n", "mov",
			suffix, "%rax", t->l);
	}

	return;
}

/**
 *
 * @brief Convert TAC representation into valid
 * target x86_64 code and output to .s file.
 *
 * @param t The linked list of TAC code to convert.
 * @param ts TAC stack used to determine instruction suffixes
 * by finding operand declarations.
 */
static void emit_tacs(struct tac* t, struct tac_stack* ts)
{
	if (!t)
		return;

	char* suffix = get_instruction_suffix(t->l, t->r, ts);
	char* prefix = get_instruction_prefix(t, ts);

	// fprintf(obj_fp, "# %s %s, %s\n", t->op, t->l, t->r);

	if (strcmp(t->op, "==") == 0) {
		fprintf(obj_fp, "\t%s%s %s, %s\n", "cmp",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "!=") == 0) {
		fprintf(obj_fp, "\t%s%s %s, %s\n", "cmp",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "je") == 0) {
		fprintf(obj_fp, "\tje %s\n", t->l);
	}
	else if (strcmp(t->op, "jne") == 0) {
		fprintf(obj_fp, "\tjne %s\n", t->l);
	}
	else if (strcmp(t->op, "jmp") == 0) {
		fprintf(obj_fp, "\tjmp %s\n", t->l);
	}
	else if (strcmp(t->op, "=") == 0) {
		fprintf(obj_fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, t->l);
	}
	else if (strstr(t->op, "=&")) {
		fprintf(obj_fp, "\t%s %s, %s\n", "leaq", t->r, "%r9");
		fprintf(obj_fp, "\t%s %s, %s\n", "movq", "%r9", t->l);
	}
	else if (strcmp(t->op, "r2i") == 0) {
		fprintf(obj_fp, "\t%s %s, %s\n", "cvttsd2si",
			t->r, t->l);
	}
	else if (strcmp(t->op, "cdf") == 0) {
		fprintf(obj_fp, "\tcld\n");
	}
	else if (strcmp(t->op, "rep") == 0) {
		fprintf(obj_fp, "\t%s %s%s\n",
			t->op, t->l, suffix_from_type(t->r));
	}
	else if (strcmp(t->op, "push") == 0) {
		fprintf(obj_fp, "\t%s%s %s\n", "push",
			"q", t->r);
	}
	else if (strcmp(t->op, "L") == 0) {
		fprintf(obj_fp, "\n%s\n", t->l);
	}
	else if (strcmp(t->op, "+") == 0) {
		fprintf(obj_fp, "\t%s%s %s, %s\n", "add",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "-") == 0) {
		fprintf(obj_fp, "\t%s%s %s, %s\n", "sub",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "*") == 0) {
		fprintf(obj_fp, "\t%s%s%s %s, %s\n", prefix, "mul",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "/") == 0) {
		add_division(t, obj_fp, suffix);
	}
	else if (strcmp(t->op, "call") == 0) {
		if (strcmp(t->l, "__exit__") == 0) {
			fprintf(obj_fp, "\tmovq $60, %%rax\n");
			fprintf(obj_fp, "\tsyscall\n");
		}
		else if (strcmp(t->l, "__real2int__") == 0) {
			printf("ignoring real2int call\n");
		}
		else {
			fprintf(obj_fp, "\t%s %s\n", "call", t->l);
		}
	}
	else if (strcmp(t->op, "calli") == 0) {
		fprintf(obj_fp, "\t%s *%s\n", "call", t->l);
	}
	else if (strcmp(t->op, "<<") == 0) {
		fprintf(obj_fp, "\t%s %s, %s\n", "mov", t->r, "%cl");
		fprintf(obj_fp, "\t%s %s, %s\n", "shl", "%cl", t->l);
	}
	else if (strcmp(t->op, ">>") == 0) {
		fprintf(obj_fp, "\t%s %s, %s\n", "mov", t->r, "%cl");
		fprintf(obj_fp, "\t%s %s, %s\n", "shr", "%cl", t->l);
	}
	else if (strcmp(t->op, "dbg") == 0) {
		fprintf(obj_fp, "\t.loc 1 %s\n", t->r);
	}
	else if (strcmp(t->op, "add_stack") == 0) {
		int mod = 0;
		if (strcmp(t->r, "byte") == 0) {
			mod = 1;
			mod = 1;
		}
		else if (strcmp(t->r, "int") == 0) {
			mod = 8;
		}
		else if (strcmp(t->r, "real") == 0) {
			mod = 16;
		}
		int total = mod * atoi(t->l);
		fprintf(obj_fp, "\t%s $%d, %s\n", "addq", total, "%rsp");
	}
	else if (strcmp(t->op, "sub_stack") == 0) {
		int mod = 0;
		if (strcmp(t->r, "byte") == 0) {
			mod = 1;
		}
		else if (strcmp(t->r, "int") == 0) {
			mod = 8;
		}
		else if (strcmp(t->r, "real") == 0) {
			mod = 16;
		}
		int total = mod * atoi(t->l);
		fprintf(obj_fp, "\t%s $%d, %s\n", "subq", total, "%rsp");
	}
	else {
		// printf("UNKNOWN TAC %s %s %s\n", t->l, t->op, t->r);
	}

	emit_tacs(t->next, ts);

	return;
}

/**
 * @brief Output stack declarations to section of .s
 * file prior to TAC code. Variable types are considered
 * in their declarations. Operands should already be
 * converted appropriately.
 *
 * @param s TAC stack containing declarations.
 *
 * @return The size of the stack needed to be push'ed.
 */
static int emit_stack(const struct tac_stack* s)
{
	struct tac* t = s->declares;
	int stack_size = 0;
	int size = 0;

	fprintf(obj_fp, "\n");

	while (t) {
		if (strcmp(t->r, "byte") == 0) {
			if ((size = (1 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(obj_fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(obj_fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else if (strcmp(t->r, "int") == 0 || strcmp(t->r, "fn") == 0) {
			if ((size = (8 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(obj_fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(obj_fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else if (strcmp(t->r, "real") == 0) {
			if ((size = (16 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(obj_fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(obj_fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else {
			fprintf(obj_fp, ".equ %s, -%d\n", t->l, stack_size);
		}

		t = t->next;
	}
	return ((stack_size + 8 + 15) & ~0xF) - 8;
}

/**
 * @brief Output static declarations in _globl.
 * TODO: not yet used.
 *
 * @param s TAC 'stack' containing global declarations.
 */
static void emit_static(const struct tac_stack* s)
{
	struct tac* t = s->declares;
	char* sub = NULL;

	while (t) {
		if (strcmp(t->r, "byte") == 0) {
			fprintf(obj_fp, "%s:\n", t->l);
			fprintf(obj_fp, "\t.quad ");
			for (int i = 0; i < atoi(t->op) - 1; i++) {
				fprintf(obj_fp, "0, ");
			}
			fprintf(obj_fp, "0\n\n");
		}
		else if (strcmp(t->r, "int") == 0) {
			fprintf(obj_fp, "%s:\n", t->l);
			fprintf(obj_fp, "\t.quad ");
			for (int i = 0; i < atoi(t->op) - 1; i++) {
				fprintf(obj_fp, "0, ");
			}
			fprintf(obj_fp, "0\n\n");
		}
		else if (strcmp(t->r, "real") == 0) {
			fprintf(obj_fp, "%s:\n", t->l);
			fprintf(obj_fp, "\t.double ");
			for (int i = 0; i < atof(t->op) - 1; i++) {
				if ((sub = strstr(t->l, "_double_"))) {
					fprintf(obj_fp, "%lf, ", atof(&t->l[strlen("_double_")]));
				} else {
					fprintf(obj_fp, "0, ");
				}
			}
			if ((sub = strstr(t->l, "_double_"))) {
				fprintf(obj_fp, "%lf\n\n", atof(&t->l[strlen("_double_")]));
			} else {
				fprintf(obj_fp, "0\n\n");
			}
		}
		t = t->next;
	}
	return;
}

/**
 * @brief Handle if 'global' section or
 * user-defined function. Output stack, code
 * and exit as necessary.
 *
 * @param f TAC function.
 */
static void emit_func(struct tac_func* f)
{
	if (!f)
		return;
	printf("amd64 emitting %s\n", f->name);
	int stack_size = 0;
	if (strcmp(f->name, "global") == 0) {
		fprintf(obj_fp, "\n\t.globl _start\n\t.section .data\n");
		emit_static(f->stack);
		fprintf(obj_fp, "\n\t.section .text\n");
	} else {
		stack_size = emit_stack(f->stack);
		fprintf(obj_fp, "\n%s:\n", f->name);
		fprintf(obj_fp, "\tenter $%d, $0\n", stack_size);

		emit_tacs(f->stms, f->stack);
		if (strcmp(f->name, "_start") == 0) {
			fprintf(obj_fp, "\tmovq %%rax, %%rdi\n");
			fprintf(obj_fp, "\tmovq $60, %%rax\n");
			fprintf(obj_fp, "\tsyscall\n");
		} else {
			fprintf(obj_fp, "\tleave\n");
			fprintf(obj_fp, "\tret\n");
		}
	}

	emit_func(f->next);

	return;
}

/**
 * @brief Create new file for .s code,
 * declare debug file name and output converted TAC.
 *
 * @param fname Filename for target code to be outputted to.
 */
int amd64_emit(const char* fname, struct tac_func* tf)
{
	obj_fp = fopen(fname, "w");
	printf("compiling to %s\n", fname);
	fprintf(obj_fp, "\t.file 1 \"%s\"\n", fileName);

	backpatch(tf, tf);
	emit_func(tf);

	fclose(obj_fp);
	return 0;
}
