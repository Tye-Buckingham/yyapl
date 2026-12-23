/*
 * @file c_amd64.c
 * @brief Converts TAC into x86_64 assembly. Drives the stages in
 * convert.c, lower.c, isel.c and frame.c (see internal.h).
 */
#include "c_amd64.h"
#include "internal.h"

#include <string.h>

/**
 * @brief Handle if 'global' section or
 * user-defined function. Output stack, code
 * and exit as necessary.
 *
 * @param f TAC function.
 */
static void emit_func(struct amd64_emitter* e, struct tac_func* f)
{
	if (!f)
		return;
	printf("amd64 emitting %s\n", f->name);
	int stack_size = 0;
	if (strcmp(f->name, "global") == 0) {
		fprintf(e->fp, "\n\t.globl _start\n\t.section .data\n");
		amd64_emit_static(e, f->stack);
		fprintf(e->fp, "\n\t.section .text\n");
	} else {
		int is_start = strcmp(f->name, "_start") == 0;
		// %rsp must be 16-byte aligned after the prologue. Already pushed:
		// %rbp (by enter), plus the return address unless this is _start.
		int pushed = is_start ? 8 : 16;
		int locals = amd64_emit_stack(e, f->stack);
		stack_size = ((locals + pushed + 15) & ~0xF) - pushed;

		fprintf(e->fp, "\n%s:\n", f->name);
		fprintf(e->fp, "\tenter $%d, $0\n", stack_size);

		amd64_emit_tacs(e, f->stms, f->stack);
		if (is_start) {
			fprintf(e->fp, "\tmovq %%rax, %%rdi\n");
			fprintf(e->fp, "\tmovq $60, %%rax\n");
			fprintf(e->fp, "\tsyscall\n");
		} else {
			fprintf(e->fp, "\tleave\n");
			fprintf(e->fp, "\tret\n");
		}
	}

	emit_func(e, f->next);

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
	struct amd64_emitter e = { .fp = fopen(fname, "w") };
	if (!e.fp) {
		fprintf(stderr, "amd64_emit: can't open %s\n", fname);
		return 1;
	}
	printf("compiling to %s\n", fname);
	fprintf(e.fp, "\t.file 1 \"%s\"\n", fileName);

	amd64_backpatch(tf, tf);
	emit_func(&e, tf);

	fclose(e.fp);
	return 0;
}
