/*
 * @file internal.h
 * @brief Private to the amd64 backend: shared types and the
 * functions each stage exposes to the others.
 *
 * Pipeline, driven by c_amd64.c:
 *   convert - TAC registers/operands to amd64 operands
 *   lower   - spills, scratch moves, peephole
 *   isel    - TAC to instructions
 *   frame   - stack and static layout
 */
#ifndef AMD64_INTERNAL_H
#define AMD64_INTERNAL_H

#include <stdio.h>

#include "tac.h"

/* Output state, passed to every stage that writes assembly. */
struct amd64_emitter {
	FILE* fp; /* output .s file */
};

/* used to determine which register to use for type */
enum reg_kind {
	REG_BYTE,
	REG_INT,
	REG_REAL,
	REG_FN,
	NOT_REG
};

/* regs.c */
int amd64_is_byte_reg(const char* l, const char* r);
int amd64_is_int_reg(const char* l, const char* r);
int amd64_is_real_reg(const char* l, const char* r);
char* amd64_get_temp_register(const char* n, enum reg_kind rk);
char* amd64_get_arg_register(const char* n, enum reg_kind rk);
char* amd64_get_param_register(const char* n, enum reg_kind rk);
char* amd64_get_ret_register(enum reg_kind rk);
char* amd64_get_exit_register(enum reg_kind rk);
char* amd64_get_matching_scratch(const char* reg);
char* amd64_get_scratch_register(const char* reg);

/* convert.c */
void amd64_convert_regs(struct tac** tp, struct tac_func* lowest, struct tac_func* global);

/* lower.c */
void amd64_backpatch(struct tac_func* tf, struct tac_func* global);

/* isel.c */
void amd64_emit_tacs(struct amd64_emitter* e, struct tac* t, struct tac_stack* ts);

/* frame.c */
int amd64_emit_stack(struct amd64_emitter* e, const struct tac_stack* s);
void amd64_emit_static(struct amd64_emitter* e, const struct tac_stack* s);

#endif /* AMD64_INTERNAL_H */
