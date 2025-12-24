#ifndef RET_H
#define RET_H

struct sym;
struct exp;
struct call;
struct array_index;

enum ret_kind {
	RET_EXP,
	RET_SYM,
	RET_CALL,
	RET_NULL
};

struct ret {
	enum ret_kind kind;
	union {
		struct {
			struct symbol* sym;
			struct array_index* offset;
		} id;
		struct exp* exp;
		struct call* call;
	} u;
};

struct ret* make_ret_sym(struct symbol* s, struct array_index* s_offset);
struct ret* make_ret_exp(struct exp* e);
struct ret* make_ret_call(struct call* c);
struct ret* make_ret_null(void);
void ret_add_tac(struct ret* r);
void ret_free(struct ret* r);

#endif /* RET_H */
