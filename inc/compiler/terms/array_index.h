#ifndef ARRAY_INDEX_H
#define ARRAY_INDEX_H

struct exp;

enum array_index_type {
	AI_INT,
	AI_EXP
};

struct array_index {
	enum array_index_type type;
	union {
		int num;
		char* reg;
	} u;
};

struct array_index* make_int_array_index(int num);
struct array_index* make_exp_array_index(struct exp* e);
void array_index_free(struct array_index* ai);

#endif /* ARRAY_INDEX_H */
