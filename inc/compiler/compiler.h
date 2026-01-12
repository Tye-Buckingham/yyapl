#ifndef COMPILER_H
#define COMPILER_H

#define AMD64 1
#define RISCV 2
#define ARM   3
#define MIPS  4

struct tac_func;

int compile(int target, char* in, struct tac_func* tf);

#endif /* COMPILER_H */
