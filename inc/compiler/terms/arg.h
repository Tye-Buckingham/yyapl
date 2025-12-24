#ifndef ARG_H
#define ARG_H

#include "type_list.h"

struct call;
struct exp;
struct symbol;
struct array_index;

enum arg_kind {
	ARG_CALL,
	ARG_EXP,
	ARG_ID
};

struct arg {
	struct type_list base;
	enum arg_kind kind;
	union {
		struct {
			struct symbol* sym;
			struct array_index* offset;
		} id;
		struct exp* exp;
		struct call* call;
	} u;
};

struct arg* make_arg_sym(struct symbol* s, struct array_index* offset);
struct arg* make_arg_exp(struct exp* e);
struct arg* make_arg_call(struct call* c);
void arg_free(struct arg* a);
char* arg_get_type(struct arg* a);

#endif /* ARG_H */
