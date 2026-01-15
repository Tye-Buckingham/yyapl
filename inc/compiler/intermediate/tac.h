#ifndef TAC_H
#define TAC_H

#include <stdint.h>

struct symbol;
struct mem_map;
struct record;

extern char* fileName;

struct spill {
	int pos;
	char* spill;
	struct spill* next;
};

struct tac {
	char* l;
	char* op;
	char* r;
	struct tac* next;
};

struct tac_stack {
	struct tac* declares;
};

struct tac_func {
	char* name;
	struct tac_stack* stack;
	struct tac* stms;
	struct mem_map* mp;
	struct mem_loc* ml;
	struct tac_func* next;
};

struct tac* Tac(void);
int tac_printf(char **strp, const char *fmt, ...);
void tac_ret_to_prev_func(void);
int get_reg(char* type);
int get_curr_reg(char* type);
char* get_err_reg(void);
int get_ret_reg(void);
int get_exit_reg(void);
void release_reg(char* type);
void release_regs(void);
void tac_add(struct tac* t);
void tac_add_func(struct symbol* f);
void tac_add_declare(struct tac* t);
void tac_add_scope(void);
void tac_remove_last(void);
void tac_init(void);
void static_add_symbol(struct symbol* s);
void stack_add_symbol(struct symbol* s);
void stack_add_record(struct record* r, struct symbol* id);
void stack_init_symbol(struct symbol* s, uint64_t value);
void stack_remove_symbol(struct symbol* s);
void stack_insert_symbol(struct tac_func* tf, struct symbol* s);
void stack_insert_record(struct tac_func* tf, struct record* r, struct symbol* id);
void stack_append_spill(struct tac_func* tf, struct spill* s, const char* sp);
void stack_prepend_spill(struct tac_func* tf, struct spill* s, const char* sp);
void spill_free(struct spill* s);
void tac_emit(void);
void tac_free(struct tac* t);
struct tac_func* tac_get_top_func(void);

#endif /* TAC_H */
