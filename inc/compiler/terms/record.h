#ifndef RECORD_H
#define RECORD_H

#include "entry.h"

struct declare_list;
struct symbol;

struct record {
	struct entry entry;
	struct declare_list* elements;
};

struct record* Record(char* id, struct declare_list* dl);
struct symbol* get_record_element(struct record* r, char* id);
void record_free(struct record* r);

#endif /* RECORD_H */
