#ifndef ARG_LIST_H
#define ARG_LIST_H

#include <stdint.h>

#include "type_list.h"

struct arg;

struct arg* Arg_List(struct arg* id0, struct arg* id1);
uint8_t validate_arg_list(struct arg* id);
void arg_list_free(struct arg* ids);

#endif /* ARG_LIST_H */
