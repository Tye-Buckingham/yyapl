#ifndef PROTOTYPE_H
#define PROTOTYPE_H


struct prototype {
	struct type_list* type_list;
	char* ret_type;
	int* copies;
};

struct prototype* Prototype(struct type_list* tl, char* rt);
int prototype_compare(struct prototype* a, struct prototype* b);
struct prototype* prototype_cpy(struct prototype* p);
void prototype_free(struct prototype* p);


#endif /* PROTOTYPE_H */
