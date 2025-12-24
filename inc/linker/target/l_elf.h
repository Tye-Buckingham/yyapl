#ifndef L_ELF_H
#define L_ELF_H

extern unsigned long final_filesz;

struct object;

int emit_elf(struct object* obj, char* out);

#endif /* L_ELF_H */
