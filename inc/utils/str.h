#ifndef STR_H
#define STR_H

#include <stdint.h>

typedef struct String {
	uint32_t size;
	char *buf;
} String;

#endif
