%option prefix="as"
%option yylineno

%{

#include "errormsg.h"

#ifdef UNIT_TEST
#include "mock.h"
#else
#include "amd64.tab.h"
#endif /* UNIT_TEST */

extern int  ascharpos;
extern char* astext;
extern int asleng;
extern int aslineno;
extern int ascolumn;
extern int DEBUG;
extern int any_errors;

int ascharpos=1;
int ascolumn=0;

#define MAX_LINE_LEN 120
extern char currentLine[MAX_LINE_LEN];
extern int currentLineLen;

static void adjust(void)
{
	if ((asleng + currentLineLen) > MAX_LINE_LEN - 1) {
		aserror("line too long");
	}
	for (int i = 0; i < asleng; i++) {
		currentLine[currentLineLen++] = astext[i];
	}
	ascharpos+=asleng;
	ascolumn+=asleng;
}

int aswrap(void)
{
	ascharpos=1;
	return 1;
}

%}

%%

\t                  {adjust(); continue;}
" "	            {adjust(); continue;}
\n	            {adjust(); EM_newline(); continue;}
","	            {adjust(); return AS_COMMA;}
"%r"


%%
