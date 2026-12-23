#ifndef C_ARM_H
#define C_ARM_H

struct tac_func;

/**
 * @brief Emit ARM assembly for the TAC list.
 *
 * @param fname Output .s path (must not be NULL).
 * @param tf    Head of the tac_func list (NULL means no functions).
 *
 * @return  0 on success
 *          1 if writing the output failed
 *         -1 if the input was malformed
 *         -2 on internal error
 */
int arm_emit(const char* fname, struct tac_func* tf);

#endif /* C_ARM_H */
