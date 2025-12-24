#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#include <stddef.h>

struct symbol;
struct entry;

struct hash_table {
	struct link** entries;
	size_t size;
};

struct hash_table* HashTable(size_t size);
void Entry(struct entry* e, const char* name, int scope);
void entry_free(struct entry* entry);
void ht_del_last(struct hash_table* ht, struct entry* entry);
void ht_rm_last(struct hash_table* ht, struct entry* entry);
int ht_exists(struct hash_table* ht, struct entry* entry);
int ht_exists_in_scope(struct hash_table* ht, struct entry* entry, int scope);
struct hash_table* ht_add(struct hash_table* ht, struct entry* entry);
void ht_free(struct hash_table* ht);
void ht_del_all(struct hash_table* ht, struct entry* entry);
struct entry* ht_lookup(struct hash_table* ht, const char* id, int scope);
void ht_del_scope(struct hash_table* ht, int scope);
struct entry* get_next(struct hash_table* ht, struct entry* prev);

#endif /* HASH_TABLE_H */
