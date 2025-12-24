#ifndef MODIFIED_PARAM_H
#define MODIFIED_PARAM_H

struct modified_param {
	int modifiers;
	char* id;
};

struct modified_param* Modified_Param(int modifiers, char* id);
void modified_param_free(struct modified_param* mi);

#endif /* MODIFIED_PARAM_H */
