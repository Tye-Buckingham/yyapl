#include "mock.h"

#include <stdio.h>

#include "hash_table.h"

int amd64parse(void) { return 0; }
int compparse(void) { return 0; }

struct hash_table* sym_table;

char* comptext = NULL;
char* amd64text = NULL;

int compcharpos = 0;
int compleng = 0;
int complineno = 0;
int compcolumn = 0;

int amd64charpos = 0;
int amd64leng = 0;
int amd64lineno = 0;
int amd64column = 0;

int DEBUG = 0;
int TARGET = 1;

int is_interface = 0;

char* fname = NULL;
char** fname_stack = NULL;
int fname_stack_size = 0;

int current_scope = 0;
int label_counter = 0;

int any_errors = 0;

int OPTMISE = 0;

FILE *compin = 0;
FILE *amd64in = 0;
