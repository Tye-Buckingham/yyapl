#ifndef COMP_H
#define COMP_H

struct exp;

extern int label_counter;

enum comp_kind {
	COMP_EQUAL,
	COMP_NOTEQUAL
};

struct comp {
	enum comp_kind kind;
	struct exp* left;
	struct exp* right;
	struct tac* cmp;
	struct tac* l_false;
};

struct comp* Comp(enum comp_kind op, struct exp* l, struct exp* r);
void comp_add_tac(struct comp* c);
void comp_free(struct comp* c);

#endif /* COMP_H */
