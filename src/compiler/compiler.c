#include "compiler.h"
#include "c_amd64.h"
#include "c_riscv.h"
#include "c_arm.h"
#include "c_mips.h"

int compile(int target, char* in, struct tac_func* tf)
{
	if (target == AMD64) {
		return amd64_emit(in, tf);
	}
	// c3 lib
	else if (target == RISCV) {
		return riscv_emit(in, tf);
	}
	// rust lib
	else if (target == ARM) {
		return arm_emit(in, tf);
	}
	// zig lib
	else if (target == MIPS) {
		return mips_emit(in, tf);
	}
	return 0;
}
