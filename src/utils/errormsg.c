#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "errormsg.h"
#include "tac.h"

#ifdef UNIT_TEST
#include "mock.h"
#else
#include "comp.tab.h"
#include "amd64.tab.h"
#endif /* UNIT_TEST */

extern int  compcharpos;
extern char* comptext;
extern int compleng;
extern int complineno;
extern int compcolumn;

extern int  amd64charpos;
extern char* amd64text;
extern int amd64leng;
extern int amd64lineno;
extern int amd64column;

extern int DEBUG;
extern int any_errors;

char currentLine[MAX_LINE_LEN];
int currentLineLen = 1;

char* fileName = "";

extern FILE *compin;
FILE errorFile;

void EM_newline(int lineno)
{
	if (DEBUG == 1) {
		struct tac* t = Tac();
		t->op = strdup("dbg");
		t->l = strdup(fileName);
		tac_printf(&t->r, "%d", lineno);
		tac_add(t);
	}
	memset(currentLine, 0, sizeof(currentLine));
	currentLineLen = 0;
	compcolumn = amd64column = 0;
}

void EM_error(int pos, int len, int charpos, int lineno, const char *message,...)
{va_list ap;

	any_errors = 1;

	fprintf(stderr, "%s", currentLine);

	int tabs = 0;

	for(int i = 0; i < currentLineLen - 1 && i < pos; i++) {
		if (currentLine[i] == '\t') {
			tabs++;
		}
	}
	if (currentLine[currentLineLen-1] != '\n') {
		char c;
		int i = 0;
		FILE *peek = fopen(fileName, "r");
		if (!peek) {
			fprintf(stderr, "fopen failed\n");
			return;
		}

		if (fseek(peek, charpos-1, SEEK_SET) != 0) {
			fprintf(stderr, "fseek failed\n");
			fclose(peek);
			return;
		}
		while ((c = fgetc(peek)) != EOF && c != '\n' && i < MAX_LINE_LEN-1) {
			i++;
			printf("%c", c);
		}
		printf("\n");
		fclose(peek);
	}

	for (int i = 0; i < tabs; i++) fputc('\t', stderr);
	for (int i = 0; i < pos-tabs; i++) fputc(' ', stderr);
	for (int i = 0; i < len; i++) fputc('^', stderr);
	fputc('\n', stderr);

	fprintf(stderr,"%s:%d.%d: ",fileName, lineno, pos);

	va_start(ap,message);
	vfprintf(stderr, message, ap);
	va_end(ap);
	fprintf(stderr,"\n");

}

void EM_reset(FILE** fp, char* fname)
{
	currentLineLen = 1;
	memset(currentLine, 0, MAX_LINE_LEN);
	fileName=fname;
	*fp = fopen(fname,"r");
	if (!*fp) {EM_error(0, 0, 0, 0, "cannot open"); exit(1);}
}

void comperror(const char* s)
{
	printf("comperror\n");
	EM_error(compcolumn-compleng, compleng, compcharpos, complineno, s);
}

void amd64error(const char* s)
{

	printf("aserror %s\n", amd64text);
	EM_error(amd64column-amd64leng, amd64leng, amd64charpos, amd64lineno, s);
}
