/*
 * @file frame.c
 * @brief Stack frame and static data layout.
 */
#include "internal.h"

#include <stdlib.h>
#include <string.h>

/**
 * @brief Output stack declarations to section of .s
 * file prior to TAC code. Variable types are considered
 * in their declarations. Operands should already be
 * converted appropriately.
 *
 * @param s TAC stack containing declarations.
 *
 * @return Bytes of locals (not aligned; caller aligns the frame).
 */
int amd64_emit_stack(struct amd64_emitter* e, const struct tac_stack* s)
{
	struct tac* t = s->declares;
	int stack_size = 0;
	int size = 0;

	fprintf(e->fp, "\n");

	while (t) {
		if (strcmp(t->r, "byte") == 0) {
			if ((size = (1 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(e->fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(e->fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else if (strcmp(t->r, "int") == 0 || strcmp(t->r, "fn") == 0) {
			if ((size = (8 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(e->fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(e->fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else if (strcmp(t->r, "real") == 0) {
			if ((size = (16 * atoi(t->op))) > 0) {
				stack_size += size;
				fprintf(e->fp, ".equ %s, -%d\n", t->l, stack_size);
			} else {
				char* num = &strstr(t->l, "spillar_")[strlen("spillar_")];
				int pos = atoi(num) + 1;
				fprintf(e->fp, ".equ %s, %d\n", t->l, (pos * 8) + 8);
			}
		}
		else if (t->r[0] == '\0' && strcmp(t->op, "0") == 0) {
			// record header: no space, aliases its first member
			fprintf(e->fp, ".equ %s, -%d\n", t->l, stack_size);
		}
		else {
			fprintf(stderr, "emit_stack: unknown type '%s' for '%s'\n", t->r, t->l);
			exit(1);
		}

		t = t->next;
	}
	return stack_size;
}

/**
 * @brief Output static declarations in _globl.
 * TODO: not yet used.
 *
 * @param s TAC 'stack' containing global declarations.
 */
void amd64_emit_static(struct amd64_emitter* e, const struct tac_stack* s)
{
	struct tac* t = s->declares;
	char* sub = NULL;

	while (t) {
		if (strcmp(t->r, "byte") == 0) {
			fprintf(e->fp, "%s:\n", t->l);
			fprintf(e->fp, "\t.byte ");
			for (int i = 0; i < atoi(t->op) - 1; i++) {
				fprintf(e->fp, "0, ");
			}
			fprintf(e->fp, "0\n");
			fprintf(e->fp, "\t.balign 8\n\n");
		}
		else if (strcmp(t->r, "int") == 0) {
			fprintf(e->fp, "%s:\n", t->l);
			fprintf(e->fp, "\t.quad ");
			for (int i = 0; i < atoi(t->op) - 1; i++) {
				fprintf(e->fp, "0, ");
			}
			fprintf(e->fp, "0\n\n");
		}
		else if (strcmp(t->r, "real") == 0) {
			fprintf(e->fp, "%s:\n", t->l);
			fprintf(e->fp, "\t.double ");
			for (int i = 0; i < atof(t->op) - 1; i++) {
				if ((sub = strstr(t->l, "_double_"))) {
					fprintf(e->fp, "%lf, ", atof(&t->l[strlen("_double_")]));
				} else {
					fprintf(e->fp, "0, ");
				}
			}
			if ((sub = strstr(t->l, "_double_"))) {
				fprintf(e->fp, "%lf\n\n", atof(&t->l[strlen("_double_")]));
			} else {
				fprintf(e->fp, "0\n\n");
			}
		}
		t = t->next;
	}
	return;
}
