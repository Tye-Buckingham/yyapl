#ifndef FUNC_H
#define FUNC_H

struct scope;
struct symbol;

struct func {
	struct symbol* symbol;
	struct scope* scope;
};

struct func* Func(struct symbol* sym, struct scope* s);
void func_free(struct func* f);
void func_add_tac(struct func* f);

#endif /* FUNC_H */
