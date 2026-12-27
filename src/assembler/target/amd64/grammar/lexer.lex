/* %option debug */
%option prefix="amd64"
%option yylineno

%{

#include <stdio.h>
#include <stdlib.h>

#include "errormsg.h"
#include "amd64.tab.h"
#include "str.h"

#ifdef UNIT_TEST
#include "mock.h"
#else
#include "amd64.tab.h"
#endif /* UNIT_TEST */

extern int amd64charpos;
extern char* amd64text;
extern int amd64leng;
extern int amd64lineno;
extern int amd64column;
extern int DEBUG;
extern int any_errors;

static struct String str = { 0 };

int amd64charpos=1;
int amd64column=0;

extern char currentLine[];
extern int currentLineLen;

static void append_to_str(char c)
{
	str.buf = realloc(str.buf, str.size + 2);
	str.buf[str.size++] = c;
	str.buf[str.size] = '\0';
}

static void adjust(void)
{
	if ((amd64leng + currentLineLen) > MAX_LINE_LEN - 1) {
		amd64error("line too long");
		return;
	}
	for (int i = 0; i < amd64leng; i++) {
		currentLine[currentLineLen++] = amd64text[i];
	}
	amd64charpos+=amd64leng;
	amd64column+=amd64leng;
}

static int amd64wrap(void)
{
	amd64charpos=1;
	return 1;
}

%}
%x STR
%%

\t                  {adjust(); continue;}
" "	            {adjust(); continue;}
\n	            {adjust(); EM_newline(amd64lineno); continue;}
","	            {adjust(); return AMD64_COMMA;}
"\+"	            {adjust(); return AMD64_PLUS;}
"-"	            {adjust(); return AMD64_MINUS;}
"("	            {adjust(); return AMD64_LBRACK;}
")"	            {adjust(); return AMD64_RBRACK;}
"*"	            {adjust(); return AMD64_DEREF;}

".equ"              {adjust(); return AMD64_EQU;}
".loc"              {adjust(); return AMD64_LOC;}
".file"             {adjust(); return AMD64_FILE;}
".include"          {adjust(); return AMD64_INCLUDE;}
".quad"             {adjust(); return AMD64_QUAD;}
".double"           {adjust(); return AMD64_DBL;}
".globl"            {adjust(); return AMD64_GLOBAL;}
".section"          {adjust(); return AMD64_SECTION;}

%[a-z0-9]+          {adjust(); amd64lval.reg = strdup(amd64text); return AMD64_REG; }
[_a-z0-9][\._a-z0-9]+\:         {adjust(); amd64lval.label = strdup(amd64text); return AMD64_LABEL; }
\$[0-9]+            {adjust(); amd64lval.num = atoi(&amd64text[1]); return AMD64_IMM; }
[-+]?[0-9]+\.[0-9]+  {adjust(); amd64lval.num = atof(amd64text); return AMD64_FP; }
[-+]?[0-9]+         {adjust(); amd64lval.num = atoi(amd64text); return AMD64_NUM; }
\"                  {adjust(); str.size=0; str.buf=(int8_t*)calloc(1, sizeof(int8_t)); BEGIN(STR);}
\.[_a-z0-9]+        {adjust(); amd64lval.id = strdup(amd64text); return AMD64_SEC_ID; }
[_a-z0-9][\._a-z0-9]+          {adjust(); amd64lval.id = strdup(amd64text); return AMD64_ID; }
.	            {adjust(); amd64error("illegal token"); continue;}

<STR>{
  \" {
        adjust();
        BEGIN(INITIAL);
        amd64lval.str = strdup(str.buf);
        return AMD64_STR;
  }
  . {
        adjust();
        char *yptr=amd64text;
        append_to_str(*yptr);
  }
}


%%
