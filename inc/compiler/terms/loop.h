#ifndef LOOP_H
#define LOOP_H

#include <stdint.h>

#include "cond.h"

struct loop {
	struct cond* cond;
};

struct loop* Loop(struct cond* c);
void loop_free(struct loop* l);
int loop_start_add_tac(void);
void loop_add_tac(struct loop* l, int n);

#endif /* LOOP_H */
