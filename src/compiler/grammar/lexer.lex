/* %option debug */
%option prefix="comp"
%option yylineno
%{

#include <stdio.h>

#include <string.h>
#include "errormsg.h"
#include "tac.h"
#include "str.h"
#include "comp.tab.h"
#include "symbol.h"
#include "hash_table.h"

int compcharpos=1;
int compcolumn=0;
int commentNesting = 0;
extern int current_scope;
extern struct hash_table* sym_table;
static struct String str = { 0 };
int is_interface = 0;
extern char** interface_dirs;
extern int interface_dir_count;
extern char* fname;
extern char** fname_stack;
extern int fname_stack_size;

extern char currentLine[];
extern int currentLineLen;

void push_fname(char* name)
{
	char* base = strrchr(name, '/');
	base = base ? base + 1 : name;
	char* temp = strdup(base);
	char* dot = strrchr(temp, '.');
	if (dot) *dot = '\0';

	if (fname_stack_size == 0) {
		fname_stack = (char**)malloc(1 * sizeof(char*));
		fname_stack[fname_stack_size++] = strdup(temp);
	}
	fname_stack = (char**)realloc(fname_stack, (++fname_stack_size) * sizeof(char*));
	fname_stack[fname_stack_size-1] = strdup(temp);
	return;
}

void pop_fname(void)
{
	if (fname_stack_size != 0) {
		fname = strdup(fname_stack[fname_stack_size-1]);
		free(fname_stack[--fname_stack_size]);
	}
	return;
}

int compwrap(void)
{
	compcharpos=1;
	return 1;
}

static void adjust(void)
{
	if ((compleng + currentLineLen) > MAX_LINE_LEN - 1) {
		comperror("line too long");
	}
	for (int i = 0; i < compleng; i++) {
		currentLine[currentLineLen++] = comptext[i];
	}
	compcharpos+=compleng;
	compcolumn+=compleng;
}

static void append_to_str(char c)
{
	str.buf = realloc(str.buf, str.size + 2);
	str.buf[str.size++] = c;
	str.buf[str.size] = '\0';
}

%}
%x STR
%x INCL
%%

%>.*                {adjust(); continue;}
\t                  {adjust(); continue;}
" "	            {adjust(); continue;}
\n	            {adjust(); EM_newline(complineno); continue;}
","	            {adjust(); return COMMA;}
[0-9]+\.[0-9]+	    {adjust(); complval.real=atof(comptext); return REAL;}
[0-9]+	            {adjust(); complval.num=atoi(comptext); return INT;}
b[01]{1,8} {
	 adjust();
	 unsigned char result = 0;
	 char* text = comptext;
	 text++;
	 while (*text == '0' || *text == '1') {
		 result = (result << 1) | (*text - '0');
		 text++;
	 }
	 complval.byte=result;
	 return BYTE;
        }
0x[0-9a-fA-F]{1,8} {
	adjust();
	char *endptr;
	char* text = comptext;
	long result = strtol(text, &endptr, 0);
	complval.byte=result;
	return BYTE;
}

"<-" {adjust(); return ASSIGN;}
"->" {adjust(); return FUNCTION;}
"==" {adjust(); return EQUAL;}
"!=" {adjust(); return NOTEQUAL;}
"<<" {adjust(); return LSHIFT;}
">>" {adjust(); return RSHIFT;}
">"  {adjust(); return RBRACE;}
"<"  {adjust(); return LBRACE;}
"["  {adjust(); return LSQUARE;}
"]"  {adjust(); return RSQUARE;}
";"  {adjust(); return SEMICOLON;}
"{"  {adjust(); current_scope++; return LBRACK;}
"}"  {adjust(); ht_del_scope(sym_table, current_scope); current_scope--; return RBRACK;}
"("  {adjust(); return LPAREN;}
")"  {adjust(); return RPAREN;}
":"  {adjust(); return COLON;}
"||" {adjust(); return OR;}
"&&" {adjust(); return AND;}
"+"  {adjust(); return PLUS;}
"-"  {adjust(); return MINUS;}
"/"  {adjust(); return DIVIDE;}
"*"  {adjust(); return MULTIPLY;}
"\."  {adjust(); return DOT;}

"_start" {adjust(); complval.id = strdup(comptext); return ID;}
"return" {adjust(); return RETURN;}
"copy" {adjust(); return COPY;}
"real" {adjust(); complval.type = strdup("real"); return TYPE;}
"int" {adjust(); complval.type = strdup("int"); return TYPE;}
"byte" {adjust(); complval.type = strdup("byte"); return TYPE;}
"fn" {adjust(); complval.type = strdup("fn"); return TYPE;}
"void" {adjust(); complval.type = strdup("void"); return TYPE;}
"record" {adjust(); return RECORD;}
"recorddef" {adjust(); return RECORDDEF;}
"shared" {adjust(); return SHARED;}
"exit" {adjust(); return EXIT;}
"real2int" {adjust(); return REAL2INT;}
"from" {adjust(); return FROM;}
"async" {adjust(); return ASYNC;}
"await" {adjust(); return AWAIT;}
"include" { BEGIN(INCL); }

\"                           {adjust(); str.size=0; str.buf=(char*)calloc(1, sizeof(char)); BEGIN(STR);}
[a-zA-Z][_a-zA-Z0-9]*         {adjust(); complval.id = strdup(comptext); return ID;}
.	                     {adjust(); comperror("illegal token");}

<STR>{
  \" {
        adjust();
        BEGIN(INITIAL);
        complval.str = strdup(str.buf);
        return STRING;
  }
  . {
        adjust();
        char *yptr=comptext;
        append_to_str(*yptr);
  }

}

<INCL>{
	[ \t]* { adjust(); continue; }
	[a-zA-Z][_a-zA-Z0-9]*; {
		char err[256];
		comptext[strlen(comptext) - 1] = '\0';
		char path[1024] = { 0 };
		int found = 0;
		for(int i = 0; i < interface_dir_count; i++) {
			snprintf(path, sizeof(path), "%s/%s.int", interface_dirs[i], comptext);
			if (access(path, F_OK) == 0) {
				found = 1;
				break;
			}
		}
		compin = found ? fopen(path, "r") : NULL;

		if (!compin) {
			if (interface_dir_count == 0) {
				snprintf(
					err,
					sizeof(err),
					"Error: cannot include %s, no --interface_dirs given",
					comptext);
			}
			else {
				snprintf(
					err,
					sizeof(err),
					"Error: file %s.int could not be found in --interface_dirs",
					comptext);
			}
			comperror(err);
			exit(1);
		}
		fname = strdup(path);
		push_fname(comptext);
		is_interface = 1;
		comppush_buffer_state(comp_create_buffer(compin, YY_BUF_SIZE));
		BEGIN(INITIAL);
	}
}

<<EOF>> {
	is_interface = 0;
	pop_fname();
	comppop_buffer_state();
	if (!YY_CURRENT_BUFFER) {
		yyterminate();
	}
}

%%
