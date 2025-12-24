#ifndef AND_H
#define AND_H

struct and {
	struct tac* cmp;
	struct tac* l_false;
};

extern int label_counter;

struct and* And(void);
void and_add_tac(struct and* a);
void and_free(struct and* a);

#endif /* AND_H */
