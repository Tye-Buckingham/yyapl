#ifndef ERROR_MSG_H
#define ERROR_MSG_H

#include <stdio.h>

#define MAX_LINE_LEN 1024

extern int EM_anyErrors;

void EM_newline(int);

extern int EM_tokPos;

void EM_error(int, int, int, int, const char*,...);
void EM_impossible(char*,...);
void EM_reset(FILE** fp, char* filename);
void comperror(const char* s);
void amd64error(const char* s);

#endif /* ERROR_MSG_H */
