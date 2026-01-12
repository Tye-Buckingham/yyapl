#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "tac.h"
#include "errormsg.h"
#include "hash_table.h"
#include "amd64.tab.h"
#include "comp.tab.h"

#include "compiler.h"
#include "assembler.h"
#include "linker.h"
#include "objdump.h"

struct hash_table* sym_table;
struct hash_table* rec_table;
extern int compparse(void);
extern void push_fname(char* fname);
extern void pop_fname();
extern int amd64debug;
extern int amd64_flex_debug;

int DEBUG = 0;
int TARGET = 0;
int OPTMISE = 0;

int COMPILE = 0;
int ASSEMBLE = 0;
int LINK = 0;
int OBJDUMP = 0;
int ALL = 1;

char* fname;
char** fname_stack;
int fname_stack_size = 0;
char** interface_dirs;
int interface_dir_count;

int any_errors = 0;

extern FILE* compin;
extern FILE* amd64pin;

void parse(void)
{EM_reset(&compin, fname);
 if (compparse() == 0) /* parsing worked */
   fprintf(stderr,"Parsing successful!\n");
 else fprintf(stderr,"Parsing failed\n");
}

static void parse_args(int argc, char **argv)
{
	int in = 0;
	for (int i = 0; i < argc; i++) {
		if (strcmp(argv[i], "--in") == 0) {
			if (i + 1 < argc) {
				in = 1;
				fname = argv[++i];
			} else {
				fprintf(stderr, "--in <file_name>");
				exit(1);
			}
		}
		else if (strcmp(argv[i], "--yacc-debug") == 0) {
			amd64debug = 1;
		}
		else if (strcmp(argv[i], "--debug") == 0) {
			DEBUG = 1;
		}
		else if (strcmp(argv[i], "--lex-debug") == 0) {
			amd64_flex_debug = 1;
		}
		else if (strcmp(argv[i], "--target") == 0) {
			if (i + 1 < argc) {
				i++;
				if (strcmp(argv[i], "amd64") == 0) {
					TARGET = AMD64;
				}
				else if (strcmp(argv[i], "riscv") == 0) {
					TARGET = RISCV;
				}
				else if (strcmp(argv[i], "arm") == 0) {
					TARGET = ARM;
				}
				else if (strcmp(argv[i], "mips") == 0) {
					TARGET = MIPS;
				}
				else {
					fprintf(stderr, "unknown --target %s", argv[i]);
					exit(1);
				}
			}
			else {
				fprintf(stderr, "--target <name>");
				exit(1);
			}
		}
		else if (strcmp(argv[i], "--interface_dirs") == 0) {
			char* list = argv[++i];
			int count = 1;
			for (char *p = list; *p; p++) {
				if (*p == ',') count++;
			}
			interface_dirs = malloc(count * sizeof(char*));
			if (!interface_dirs) {
				perror("malloc");
				exit(1);
			}
			char *token = strtok(list, ",");

			while (token != NULL) {
				interface_dirs[interface_dir_count++] = token;
				token = strtok(NULL, ",");
			}

		}
		else if (strcmp(argv[i], "--optimise") == 0) {
			if (i + 1 < argc) {
				OPTMISE = atoi(argv[++i]);
			} else {
				fprintf(stderr, "--optimise <level>");
				exit(1);
			}
		}
		else if (strcmp(argv[i], "--compile") == 0) {
			COMPILE = 1;
			ALL = 0;
		}
		else if (strcmp(argv[i], "--assemble") == 0) {
			ASSEMBLE = 1;
			ALL = 0;
		}
		else if (strcmp(argv[i], "--link") == 0) {
			LINK = 1;
			ALL = 0;
		}
		else if (strcmp(argv[i], "--objdump") == 0) {
			OBJDUMP = 1;
			ALL = 0;
		}
	}
	if (in == 0) {
		fprintf(stderr, "NO IN FILE GIVEN\n");
		exit(1);
	}
	return;
}

static void make_build_path(const char *input, char *output, size_t size)
{
	const char *slash = strrchr(input, '/');
	const char *filename = slash ? slash + 1 : input;

	const char *dot = strrchr(filename, '.');
	size_t basename_len = dot ? (size_t)(dot - filename) : strlen(filename);

	snprintf(output, size, "./out/%.*s.s", (int)basename_len, filename);
}

int main(int argc, char **argv)
{
	char asmfile[256] = { 0 };
	char objfile[256] = { 0 };
	char linkfile[256] = { 0 };
	char* dot = NULL;
	struct tac_func* tf = NULL;

	parse_args(argc, argv);

	strncpy(asmfile, fname, sizeof(asmfile));
	strncpy(objfile, fname, sizeof(objfile));
	strncpy(linkfile, fname, sizeof(linkfile));

	if (OBJDUMP) {
		objdump(fname);
		return 0;
	}

	if (ALL || COMPILE) {
		sym_table = HashTable(1024);
		rec_table = HashTable(512);
		tac_init();

		fname_stack = (char**)malloc(sizeof(char*));
		fname_stack_size = 1;
		push_fname(fname);

		parse();

		if (any_errors) {
			printf("Build failed\n");
			exit(1);
		}

		make_build_path(fname, asmfile, sizeof(asmfile));
		tf = tac_get_top_func();
		compile(TARGET, asmfile, tf);

		strncpy(objfile, asmfile, sizeof(objfile));
		dot = strrchr(objfile, '.');
		*(dot + 2) = '\0';
		*(dot + 1) = 'o';

		// cleanup and optional debug
		tac_emit();
	}

	if (ALL || ASSEMBLE) {
		assemble(asmfile, objfile);
		strncpy(linkfile, objfile, sizeof(linkfile));
		dot = strrchr(linkfile, '.');
		*(dot + 2) = '\0';
		*(dot + 1) = 'e';
	}

	if (ALL || LINK) {
		char* objfiles[1] = { objfile };
		link(objfiles, 1, linkfile);
	}

	return 0;
}
