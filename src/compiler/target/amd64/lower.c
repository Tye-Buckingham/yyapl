/*
 * @file lower.c
 * @brief Fix up converted TAC so it is valid amd64: give spills
 * stack slots, add scratch moves for mem-to-mem operations,
 * and run the peephole optimiser.
 */
#include "internal.h"

#include <stdlib.h>
#include <string.h>

extern int OPTMISE;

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
	mv->l = amd64_get_scratch_register(t->r);
	mv->r = strdup(t->r);

	free(t->r);
	t->r = strdup(mv->l);

	return mv;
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
			char* s_curr_r = amd64_get_scratch_register(curr->r);
			char* s_prev_l = amd64_get_scratch_register(prev->l);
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

static struct spill* make_spill(char* name)
{
	struct spill* spill = (struct spill*)calloc(1, sizeof(struct spill));
	spill->spill = strdup(name);
	spill->pos = -1;
	spill->next = NULL;
	return spill;
}

/**
 * @brief If *operand is a spill pseudo-register with the given tag,
 * allocate it a stack slot and rewrite *operand to that slot.
 */
static void patch_spill(struct tac_func* tf, char** operand,
                        const char* tag, enum spill_kind kind)
{
	if (!*operand || !strstr(*operand, tag))
		return;

	struct spill* spill = make_spill(&(*operand)[1]);
	stack_add_spill(tf, spill, "(%rbp)", kind);
	free(*operand);
	*operand = strdup(spill->spill);
	spill_free(spill);
}

/**
 * @brief Converts TAC register represenations to
 * target registers, converts spill psuedo registers into
 * stack memory access and inserts scratch moves where needed.
 *
 * @param tf Current TAC function to be patched.
 */
void amd64_backpatch(struct tac_func* tf, struct tac_func* global)
{
	struct tac* curr = NULL;
	struct tac* prev = NULL;
	struct tac* mv;

	if (!tf) {
		return;
	}

	curr = tf->stms;

	amd64_convert_regs(&curr, tf, global);

	// add space in reverse order with
	curr = tf->stms;
	while (curr) {
		// in use on the callee
		patch_spill(tf, &curr->r, "%spillt_", SPILL_TEMP);
		patch_spill(tf, &curr->l, "%spillt_", SPILL_TEMP);
		// using spill in callee
		patch_spill(tf, &curr->l, "%spillar_", SPILL_ARG);
		patch_spill(tf, &curr->r, "%spillar_", SPILL_ARG);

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

	amd64_backpatch(tf->next, global);

}
