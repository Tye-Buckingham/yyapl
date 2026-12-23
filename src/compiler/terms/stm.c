#include <stdio.h>
#include <stdlib.h>

#include "stm.h"

#include "assign.h"
#include "declare.h"
#include "ret.h"
#include "func.h"
#include "cond.h"
#include "loop.h"
#include "call.h"
#include "record.h"
#include "hash_table.h"


struct stm* Stm(enum stm_rval_type t, void* value)
{
	struct stm* a = (struct stm*)malloc(sizeof(struct stm));
	if (!a) {
		fprintf(stderr, "malloc failed\n");
		exit(1);
	}

	a->type = t;

	switch (t) {
        case STM_RVALUE_ASSIGN:
		a->rval.assign = (struct assign*)value;
		break;
        case STM_RVALUE_DECLARE_ASSIGN:
		a->rval.declare = (struct declare*)value;
		break;
        case STM_RVALUE_FUNC:
		a->rval.func = (struct func*)value;
		break;
        case STM_RVALUE_COND:
		a->rval.cond = (struct cond*)value;
		break;
        case STM_RVALUE_LOOP:
		a->rval.loop = (struct loop*)value;
		break;
        case STM_RVALUE_RET:
		a->rval.ret = (struct ret*)value;
		break;
        case STM_RVALUE_RECORD:
		a->rval.record = (struct record*)value;
		break;
        case STM_RVALUE_CALL:
		a->rval.call = (struct call*)value;
		break;
        case STM_RVALUE_AWAIT:
		break;
	case STM_ERROR_RECOVERY:
		break;
        default:
		fprintf(stderr, "Unknown stm rval type\n");
		free(a);
		return NULL;
	}

    return a;

}

void stm_free(struct stm* s)
{

	switch (s->type) {
        case STM_RVALUE_ASSIGN:
		assign_free(s->rval.assign);
		break;
	case STM_ERROR_RECOVERY:
		break;
        case STM_RVALUE_DECLARE_ASSIGN:
		// declares owned by symbol
		// will be cleaned by scope exit
		//declare_free(s->rval.declare);
		break;
        case STM_RVALUE_FUNC:
		func_free(s->rval.func);
		break;
        case STM_RVALUE_COND:
		cond_free(s->rval.cond);
		break;
        case STM_RVALUE_LOOP:
		loop_free(s->rval.loop);
		break;
        case STM_RVALUE_RET:
		ret_free(s->rval.ret);
		break;
	case STM_RVALUE_CALL:
		call_free(s->rval.call);
		break;
	case STM_RVALUE_RECORD:
		record_free(s->rval.record);
		break;
	case STM_RVALUE_AWAIT:
		break;
	}
	free(s);
	return;
}
