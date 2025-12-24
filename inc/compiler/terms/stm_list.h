#ifndef STM_LIST_H
#define STM_LIST_H

struct stm;

struct stm_list {
	struct stm* stm;
	struct stm_list* next;
};

struct stm_list* Stm_List(struct stm_list* stm0, struct stm* stm1);
void stm_list_free(struct stm_list* stms);

#endif /* STM_LIST_H */
