#ifndef PARAM_H
#define PARAM_H

#include "type_list.h"

struct param {
	struct type_list base;
	int pointer;
	int copy;
	int num_of;
	char* name;
};

struct param* Param(const char* type, const char* name, int pointer, int copy, int num_of);
struct param* param_cpy(struct param* src);
void param_free(struct param* p);

#endif /* PARAM_H */
