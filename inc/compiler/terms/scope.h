#ifndef SCOPE_H
#define SCOPE_H

struct ret;
struct stm_list;

struct scope {
	struct stm_list* stm_list;
	struct ret* ret;
};

struct scope* Scope(struct stm_list* sl, struct ret* r);
char* scope_get_ret_type(struct scope* s);
void scope_free(struct scope* s);

#endif /* SCOPE_H */
