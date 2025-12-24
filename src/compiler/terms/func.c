#include <stdlib.h>

#include "func.h"
#include "symbol.h"
#include "scope.h"


struct func* Func(struct symbol* sym, struct scope* s)
{
	struct func* f = (struct func*)malloc(sizeof(struct func));
	f->symbol = sym;
	f->scope = s;
	return f;
}

void func_free(struct func* f)
{
	// handled by scope cleanup
	//sym_free(f->symbol);
	// can't have func without scope
	scope_free(f->scope);
	free(f);
	return;
}
