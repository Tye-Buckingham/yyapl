#ifndef DECLARE_LIST_H
#define DECLARE_LIST_H

struct symbol;

struct declare_list {
	struct symbol* declare;
	struct declare_list* next;
};

struct declare_list* Declare_List(struct declare_list* dl, struct symbol* d);
void declare_list_free(struct declare_list* d);


#endif /* DECLARE_LIST_H */
