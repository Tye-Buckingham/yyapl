#ifndef MODIFIED_ID_H
#define MODIFIED_ID_H

struct modified_id {
	int modifiers;
	char* id;
};

struct modified_id* Modified_ID(int modifiers, char* id);
void modified_id_free(struct modified_id* mi);

#endif /* MODIFIED_ID_H */
