#ifndef ID_LIST_H
#define ID_LIST_H

#include <stdint.h>

struct symbol;
struct func;
struct array_index;

struct id_list {
	struct symbol* id;
	struct array_index* id_offset;
	struct id_list* next;
};

struct id_list* ID_List(struct id_list* id0, struct symbol* id1, struct array_index* id_offset);
uint8_t validate_id_list(struct id_list* id);
void id_list_free(struct id_list* ids);

#endif /* ID_LIST_H */
