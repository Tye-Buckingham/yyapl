#ifndef OR_H
#define OR_H

struct or {
	struct tac* cmp;
	struct tac* l_false;
};

extern int label_counter;

struct or* Or(void);
void or_add_tac(struct or* o);
void or_free(struct or* o);

#endif /* OR_H */
