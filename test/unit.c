#include "tests.h"
#include "mock.h"

#include "unity.h"

void setUp(void)
{
}
void tearDown(void)
{
}

int main(void)
{
	UNITY_BEGIN();
	test_hash_table();
	test_type_checker();
	return UNITY_END();
}
