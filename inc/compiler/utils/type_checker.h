#ifndef TYPE_CHECKER_H
#define TYPE_CHECKER_H

struct hash_table;
struct scope;
struct arg;
struct assign;
struct symbol;

extern int current_scope;
extern struct hash_table* sym_table;

int type_check_call_args(struct arg* arg, struct symbol* s);
int type_check_scope_ret_func(struct symbol* func, struct scope* s);
int type_check_assignment(struct assign* a);

#endif /* TYPE_CHECKER_H */
