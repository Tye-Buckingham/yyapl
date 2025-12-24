#ifndef CALL_H
#define CALL_H

struct symbol;
struct arg;

struct hash_table;

struct call {
	struct arg* args;
	struct symbol* name;
	char* ret_type;
};

extern int current_scope;

struct call* Call(struct arg* args, struct symbol* name);
char* call_get_type(struct call* c);
void call_add_tac(struct call* c);
void call_free(struct call* c);

#endif /* CALL_H */
