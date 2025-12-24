#include "arg.h"
#include "arg_list.h"

#include <stdint.h>
#include <stdlib.h>

extern void comperror(char* s);

struct arg* Arg_List(struct arg* arg0, struct arg* arg1)
{
	struct arg* node = arg1;
	node->base.next = NULL;

	struct arg* tail = arg0;
	while (tail->base.next) {
		tail = tail->base.next;
	}
	tail->base.next = node;
	return arg0;
}

uint8_t validate_arg_list(struct arg* arg)
{
	const struct arg* p = arg;
	while (p != NULL) {
		switch (p->kind) {
		case ARG_CALL:
			if (!p->u.call) {
				comperror("Internal error: arg_list node has NULL id");
				return 1;
			}
			break;
		case ARG_EXP:
			if (!p->u.exp) {
				comperror("Internal error: arg_list node has NULL id");
				return 1;
			}
			break;
		case ARG_ID:
			if (!p->u.id.sym) {
				comperror("Internal error: arg_list node has NULL id");
				return 1;
			}
			break;
		}
		if (!p) {
			comperror("Internal error: arg_list node has NULL id");
			return 1;
		}
		p = p->base.next;
	}
	return 0;
}

void arg_list_free(struct arg* arg)
{
	if (arg == NULL)
		return;

	arg_list_free(arg->base.next);
	// cleaned up by scope end
	//sym_free(ids);
	arg_free(arg);
	return;

}
