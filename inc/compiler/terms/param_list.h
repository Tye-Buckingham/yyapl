#ifndef PARAM_LIST_H
#define PARAM_LIST_H

#include "type_list.h"

struct hash_table;

struct param* Param_List(struct param* id0, struct param* id1);
struct param* param_list_cpy(struct param* id);
int* param_list_get_copies(struct param* pl);
void param_list_add_tac(struct param* ids);
void param_list_free(struct param* ids);
void param_list_add_to_stack(struct param* ids, struct hash_table* sym_table, int current_scope);
void param_list_reg_to_stack(struct param* ids);

#endif /* PARAM_LIST_H */
