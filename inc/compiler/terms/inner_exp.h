#ifndef INNER_EXP_H
#define INNER_EXP_H

struct tac;
struct symbol;
struct array_index;

enum exp_kind {
	EXP_ID,
	EXP_INT,
	EXP_BYTE,
	EXP_REAL,
	EXP_STRING,
	EXP_CALL,
	EXP_BINOP,
	EXP_GROUP
};

enum binop_kind {
	BINOP_PLUS,
	BINOP_MINUS,
	BINOP_DIVIDE,
	BINOP_MULTIPLY,
	BINOP_LSHIFT,
	BINOP_RSHIFT
};

struct inner_exp {
	enum exp_kind kind;
	union {

		struct {
			struct symbol* sym;
			struct array_index* offset;
		} id;

		struct call* call;
		int int_val;
		char* string_val;
		unsigned char byte_val;
		double real_val;

		struct {
			enum binop_kind op;
			struct inner_exp* left;
			struct inner_exp* right;
		} binop;

		struct inner_exp* inner;
	} u;
	char* type;
};

struct inner_exp* make_id_exp(struct symbol* sym, char* type, struct array_index* id_offset);
struct inner_exp* make_call_exp(struct call* c);
struct inner_exp* make_int_exp(int val);
struct inner_exp* make_byte_exp(unsigned char val);
struct inner_exp* make_real_exp(double val);
struct inner_exp* make_string_exp(char* s);
struct inner_exp* make_binop_exp(enum binop_kind op, struct inner_exp* l, struct inner_exp* r);
struct inner_exp* make_group_exp(struct inner_exp *inner);
void inner_exp_add_tac(struct inner_exp* e, int r, struct tac* tac);
void inner_exp_free(struct inner_exp* e);

#endif /* INNER_EXP_H */
