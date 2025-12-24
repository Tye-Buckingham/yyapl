#ifndef MEM_MANAGER_H
#define MEM_MANAGER_H

struct mem_map {
	char* sym;
	char* mem;
	struct mem_map* next;
};

struct mem_loc {
	char* mapped_sym;
	char* mem_loc;
	struct mem_loc* next;
};

struct mem_loc* Mem_Loc(void);
struct mem_map* Mem_Map(void);
struct mem_map* mm_remove_mem_map(struct mem_map* mp, char* name);
void mm_clear_mem_map(struct mem_map* mp);
char* mm_get_mapped_sym(struct mem_map* mp, char* mem);
char* mm_get_mapped_mem(struct mem_map* mp, char* name);
struct mem_map* mm_add_mem_map(struct mem_map* mp, char* sym, char* mem);
struct mem_loc* mm_update_sym_loc(struct mem_loc* ml, char* mapped_sym, char* mem_loc);
char* mm_get_sym_loc(struct mem_loc* ml, char* mapped_sym);
void mem_map_free(struct mem_map* mp);
void mem_loc_free(struct mem_loc* ml);

#endif /* MEM_MANAGER_H */
