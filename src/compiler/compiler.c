#include "compiler.h"
#include "c_amd64.h"

extern int TARGET;

int compile(char* in)
{
	if (TARGET == AMD64) {
		return amd64_emit(in);
	}
	return 0;
}
