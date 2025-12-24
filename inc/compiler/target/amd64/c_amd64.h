#ifndef AMD64_H
#define AMD64_H

struct tac_func;

extern struct tac_func* tfs;

int amd64_emit(const char* fname);

#endif /* AMD64_H */
