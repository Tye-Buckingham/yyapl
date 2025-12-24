#ifndef ENTRY_H
#define ENTRY_H

#include <stdint.h>

enum entry_type {
	ENTRY_OFFSET,
	ENTRY_REFERENCE,
	ENTRY_SYMBOL,
	ENTRY_RECORD
};

struct entry {
	enum entry_type type;
	int scope;
	char* name;
};

void Entry(struct entry* e, const char* name, int scope);
uint8_t entry_equal(struct entry* s0, struct entry* s1);
void entry_free(struct entry* e);

#endif /* ENTRY_H */
