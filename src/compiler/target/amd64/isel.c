/*
 * @file isel.c
 * @brief Instruction selection: turn converted TAC into
 * amd64 instructions, choosing suffixes/prefixes by operand type.
 */
#include "internal.h"

#include <stdlib.h>
#include <string.h>

static void strip_rbp(char* stripped, const char* op)
{
	if (strstr(op, "(%rbp)")) {
		size_t len = strlen(op) - strlen("(%rbp)");
		strncpy(stripped, op, len);
		stripped[len] = '\0';
	} else {
		strcpy(stripped, op);
	}
	return;
}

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
	strip_rbp(l_comp, l_op);
	strip_rbp(r_comp, r_op);

	// may be a register
	if (amd64_is_byte_reg(l_comp, r_comp)) { return "b"; }
	else if (amd64_is_int_reg(l_comp, r_comp)) { return "q"; }
	else if (amd64_is_real_reg(l_comp, r_comp)) { return "sd"; }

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

	// neither on stack, just go for q (for now)
	if (!l_tac && !r_tac) {
		return "q";
	}

	// r operand can be a literal, so won't be on stack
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

	// both should match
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
		else {
			fprintf(stderr, "tac operands don't match\n");
			exit(1);
		}
	}

	if(!l_tac && r_tac) {
		fprintf(stderr, "l operand literal\n");
		exit(1);
	}

	// TODO: reached for fn/record-header types, partly because the
	// l_tac lookup above uses strstr(...) == 0 (matches non-matches).
	// Fix the lookup first, then make this an error.
	return "q";
}

static char* suffix_from_type(const char* type)
{
	if (strstr(type, "byte")) {
		return "b";
	}
	else if (strstr(type, "int")) {
		return "q";
	}
	else if (strstr(type, "real")) {
		// TODO: reals take 16-byte slots, so the rep count needs doubling
		return "q";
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

static void add_division(struct amd64_emitter* e, const struct tac* t, const char* suffix)
{
	if (strcmp(suffix, "sd") == 0) {
		char* scr = amd64_get_matching_scratch(t->l);
		fprintf(e->fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, scr);
		fprintf(e->fp, "\t%s%s %s, %s\n", "div",
			suffix, t->l, scr);
		free(scr);
	} else {

		fprintf(e->fp, "\txor %%rdx, %%rdx\n");
		fprintf(e->fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, "%rax");
		fprintf(e->fp, "\t%s%s %s, %s\n", "xchg",
			suffix, t->l, "%rax");
		fprintf(e->fp, "\tcqo\n");
		fprintf(e->fp, "\t%s%s %s\n", "idiv",
			suffix, t->l);
		fprintf(e->fp, "\t%s%s %s, %s\n", "mov",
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
void amd64_emit_tacs(struct amd64_emitter* e, struct tac* t, struct tac_stack* ts)
{
	if (!t)
		return;

	char* suffix = get_instruction_suffix(t->l, t->r, ts);
	char* prefix = get_instruction_prefix(t, ts);

	// fprintf(e->fp, "# %s %s, %s\n", t->op, t->l, t->r);

	if (strcmp(t->op, "==") == 0) {
		fprintf(e->fp, "\t%s%s %s, %s\n", "cmp",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "!=") == 0) {
		fprintf(e->fp, "\t%s%s %s, %s\n", "cmp",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "je") == 0) {
		fprintf(e->fp, "\tje %s\n", t->l);
	}
	else if (strcmp(t->op, "jne") == 0) {
		fprintf(e->fp, "\tjne %s\n", t->l);
	}
	else if (strcmp(t->op, "jmp") == 0) {
		fprintf(e->fp, "\tjmp %s\n", t->l);
	}
	else if (strcmp(t->op, "=") == 0) {
		fprintf(e->fp, "\t%s%s %s, %s\n", "mov",
			suffix, t->r, t->l);
	}
	else if (strstr(t->op, "=&")) {
		fprintf(e->fp, "\t%s %s, %s\n", "leaq", t->r, "%r9");
		fprintf(e->fp, "\t%s %s, %s\n", "movq", "%r9", t->l);
	}
	else if (strcmp(t->op, "r2i") == 0) {
		fprintf(e->fp, "\t%s %s, %s\n", "cvttsd2si",
			t->r, t->l);
	}
	else if (strcmp(t->op, "cdf") == 0) {
		fprintf(e->fp, "\tcld\n");
	}
	else if (strcmp(t->op, "rep") == 0) {
		fprintf(e->fp, "\t%s %s%s\n",
			t->op, t->l, suffix_from_type(t->r));
	}
	else if (strcmp(t->op, "push") == 0) {
		fprintf(e->fp, "\t%s%s %s\n", "push",
			"q", t->r);
	}
	else if (strcmp(t->op, "L") == 0) {
		fprintf(e->fp, "\n%s\n", t->l);
	}
	else if (strcmp(t->op, "+") == 0) {
		fprintf(e->fp, "\t%s%s %s, %s\n", "add",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "-") == 0) {
		fprintf(e->fp, "\t%s%s %s, %s\n", "sub",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "*") == 0) {
		fprintf(e->fp, "\t%s%s%s %s, %s\n", prefix, "mul",
			suffix, t->r, t->l);
	}
	else if (strcmp(t->op, "/") == 0) {
		add_division(e, t, suffix);
	}
	else if (strcmp(t->op, "call") == 0) {
		if (strcmp(t->l, "__exit__") == 0) {
			fprintf(e->fp, "\tmovq $60, %%rax\n");
			fprintf(e->fp, "\tsyscall\n");
		}
		else if (strcmp(t->l, "__real2int__") == 0) {
			printf("ignoring real2int call\n");
		}
		else {
			fprintf(e->fp, "\t%s %s\n", "call", t->l);
		}
	}
	else if (strcmp(t->op, "calli") == 0) {
		fprintf(e->fp, "\t%s *%s\n", "call", t->l);
	}
	else if (strcmp(t->op, "<<") == 0) {
		fprintf(e->fp, "\t%s %s, %s\n", "mov", t->r, "%cl");
		fprintf(e->fp, "\t%s %s, %s\n", "shl", "%cl", t->l);
	}
	else if (strcmp(t->op, ">>") == 0) {
		fprintf(e->fp, "\t%s %s, %s\n", "mov", t->r, "%cl");
		fprintf(e->fp, "\t%s %s, %s\n", "shr", "%cl", t->l);
	}
	else if (strcmp(t->op, "dbg") == 0) {
		fprintf(e->fp, "\t.loc 1 %s\n", t->r);
	}
	else if (strcmp(t->op, "add_stack") == 0) {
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
		fprintf(e->fp, "\t%s $%d, %s\n", "addq", total, "%rsp");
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
		fprintf(e->fp, "\t%s $%d, %s\n", "subq", total, "%rsp");
	}
	else {
		// printf("UNKNOWN TAC %s %s %s\n", t->l, t->op, t->r);
	}

	amd64_emit_tacs(e, t->next, ts);

	return;
}
