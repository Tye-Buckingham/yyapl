#ifndef EXP_H
#define EXP_H

struct tac;

struct exp {
	struct inner_exp* inner;
	struct tac* cmp;
	struct tac* l_false;
	int res_reg;
};

extern int label_counter;


struct exp* Exp(struct inner_exp* ie);
char* exp_get_type(struct exp* e);
void exp_add_tac(struct exp* e, int r);
void exp_free(struct exp* e);

#endif /* EXP_H */
