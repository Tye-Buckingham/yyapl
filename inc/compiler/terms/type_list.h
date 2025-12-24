#ifndef TYPE_LIST_H
#define TYPE_LIST_H

struct param;

struct type_list {
	char* type;
	void* next;
};

struct type_list* Type_List(struct type_list* id0, char* id1);
struct type_list* type_list_cpy(struct type_list* id);
void type_list_free(struct type_list* tl);
struct type_list* type_list_from_param_list(struct param* pl);

#endif /* TYPE_LIST_H */
