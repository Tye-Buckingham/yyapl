#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>

#include "hash_table.h"
#include "symbol.h"
#include "record.h"
#include "declare.h"
#include "entry.h"

#define FNV_OFFSET 14695981039346656037UL
#define FNV_PRIME 1099511628211UL

struct link {
	struct entry* entry;
	struct link* next;
};

static void link_free(struct link* l)
{
	switch (l->entry->type) {
	case ENTRY_SYMBOL:
		sym_free((struct symbol*)l->entry);
		break;
	case ENTRY_RECORD:
		record_free((struct record*)l->entry);
		break;
	case ENTRY_OFFSET:
	case ENTRY_REFERENCE:
		break;
	}

	free(l);

	return;
}

size_t hash(const struct hash_table* ht, const char* id)
{
	uint64_t val = FNV_OFFSET;
	size_t n = 0;
	size_t i = 0;

	n = strlen(id);

	for (; i < n; ++i) {
		val ^= (uint64_t)id[i];
		val *= FNV_PRIME;
	}
	return val % ht->size;
}

static void ht_del_bucket_shallow(struct link* l)
{
	if (!l) {
		return;
	}

	ht_del_bucket_shallow(l->next);
	free(l);
	return;
}

struct hash_table* ht_resize(struct hash_table* ht, size_t size)
{
	size_t i = 0;
	struct hash_table* nht = HashTable(size);

	for (; i < ht->size; i++) {
		struct link* curr = ht->entries[i];
		while (curr) {
			nht = ht_add(nht, curr->entry);
			curr = curr->next;
		}
	}
	for(i = 0; i < ht->size; i++) ht_del_bucket_shallow(ht->entries[i]);
	free(ht->entries);
	free(ht);

	if (!nht) {
		fprintf(stderr, "null ht after resize\n");
		exit(1);
	}

	return nht;
}

struct hash_table* ht_add(struct hash_table* ht, struct entry* entry)
{
reset:
	size_t pos = hash(ht, entry->name);

	if (pos >= ht->size) { fprintf(stderr, "bad pos\n"); exit(1); }

	struct link* head = ht->entries[pos];

	// may have been freed in del
	if (!head) {
		ht->entries[pos] = (struct link*)malloc(sizeof(struct link));
		head = ht->entries[pos];
		head->next = NULL;
		head->entry = NULL;
	}

	if (!head->entry) {
		head->entry  = entry;
		head->next = NULL;
		return ht;
	}

	// check entry matches
	if (entry_equal(head->entry, entry)) {
		printf("ht collision. resizing\n");
		ht = ht_resize(ht, ht->size * 2);
		goto reset;
	}

	struct link* curr = head;
	while (curr->next) curr = curr->next;

	// make new entry
	struct link* nl = malloc(sizeof *nl);
	if (!nl) { fprintf(stderr, "malloc failed\n"); exit(1); }
	nl->next = NULL;
	nl->entry = entry;

	curr->next = nl;

	return ht;
}

int ht_exists(struct hash_table* ht, struct entry* entry)
{
	struct link* head = ht->entries[hash(ht, entry->name)];
	if(head && head->entry) {
		return 1;
	}

	return 0;
}

int ht_exists_in_scope(struct hash_table* ht, struct entry* entry, int scope)
{
	if(ht_exists(ht, entry) &&
	   ht->entries[hash(ht, entry->name)]->entry->scope == scope) {
		return 1;
	}

	return 0;
}

struct entry* get_next(struct hash_table* ht, struct entry* prev)
{
	struct link* link = NULL;
	int8_t found = (prev == NULL);
	for(size_t i = 0; i < ht->size; i++) {
		link = ht->entries[i];
		while (link && link->entry) {
			if (found) {
				return link->entry;
			}
			else if (link->entry == prev) {
				found = 1;
			}
			link = link->next;
		}
	}
	return NULL;
}

struct entry* ht_lookup(struct hash_table* ht, const char* id, int scope)
{
	struct link* head = ht->entries[hash(ht, id)];
	while (head && head->entry) {
		if (head->entry->scope <= scope) {
			return head->entry;
		}
		head = head->next;
	}
	return NULL;
}

void ht_rm_last(struct hash_table* ht, struct entry* entry)
{
	size_t indx = hash(ht, entry->name);

	struct link* head = ht->entries[indx];

	if (!ht_exists(ht, entry)) {
		fprintf(stderr, "deleting entry that doesn't exist\n");
		exit(1);
	}

	// first entry in bucket, don't del head
	if (!head->next) {
		head->entry = NULL;
		head->next = NULL;
		return;
	}

	struct link* prev = head;
	struct link* curr = head->next;

	while (curr->next) {
		prev = curr;
		curr = curr->next;
	}

	prev->next = NULL;
	return;


}

void ht_del_last(struct hash_table* ht, struct entry* entry)
{
	size_t indx = hash(ht, entry->name);

	struct link* head = ht->entries[indx];

	if (!ht_exists(ht, entry)) {
		fprintf(stderr, "deleting entry that doesn't exist\n");
		return;
	}

	// first entry in bucket, don't del head
	if (!head->next) {
		if(head->entry) link_free(head);
		ht->entries[indx] = (struct link*)malloc(sizeof(struct link));
		head = ht->entries[indx];
		head->entry = NULL;
		head->next = NULL;
		printf("here1\n");
		return;
	}

	struct link* prev = head;
	struct link* curr = head->next;

	while (curr->next) {
		prev = curr;
		curr = curr->next;
	}

	if (curr->entry) link_free(curr);

	prev->next = NULL;
	return;
}

void ht_del_all(struct hash_table* ht, struct entry* entry)
{
	while(ht_exists(ht, entry)) ht_del_last(ht, entry);
}

void ht_del_bucket(struct link* l)
{
	if (!l) {
		return;
	}

	ht_del_bucket(l->next);
	free(l);
	return;
}

void ht_del_scope(struct hash_table* ht, int scope)
{
	for (size_t i = 0; i < ht->size; i++) {
		struct link *curr = ht->entries[i];
		struct link *prev = NULL;

		while (curr) {
			if (curr->entry && curr->entry->scope == scope) {
				// node to delete
				struct link *tmp = curr;

				if (!prev) {
					// removing head node
					ht->entries[i] = curr->next;
				} else {
					prev->next = curr->next;
				}

				curr = curr->next;
				link_free(tmp);
			} else {
				prev = curr;
				curr = curr->next;
			}
		}
	}
}

void ht_free(struct hash_table* ht)
{

	for(size_t i = 0; i < ht->size; i++) {
		ht_del_bucket(ht->entries[i]);
	}
	free(ht->entries);
	free(ht);
	return;
}

struct hash_table* HashTable(size_t size)
{
	size_t i = 0;
	struct hash_table* ht = (struct hash_table*)malloc(sizeof(struct hash_table));
	ht->entries = (struct link**)malloc(size * sizeof(struct link*));
	ht->size = size;
	for(; i < size; i++) {
		ht->entries[i] = (struct link*)malloc(sizeof(struct link));
		ht->entries[i]->entry = NULL;
		ht->entries[i]->next = NULL;
	}
	return ht;
}
