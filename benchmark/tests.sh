#!/bin/bash

declare -A benchmarks=(
    ["cond"]=10
    ["small"]=41
    ["spill"]=25
    ["comp"]=2
    ["scope_assign"]=3
    ["compound_exp"]=32
    ["ret_exp"]=15
    ["assign_self"]=15
    ["complex_exp"]=13
    ["shift_r"]=2
    ["shift_l"]=8
    ["exit"]=255
    ["lambda"]=6
    ["passing_lambda"]=13
    ["passing_func_pointer"]=12
    ["nested_call"]=36
    ["fn"]=20
    ["array"]=35
    ["typedef"]=3
    ["copy"]=35
    ["func_type"]=58
    ["compound_exp_minus"]=10
    ["compound_exp_all"]=12 # (12.5) but remainder is gone
    ["real_compound_exp_all"]=54
    ["include"]=10
    ["cond_plain"]=7
    ["loop"]=16
    # ["thread"]=10 needs libs linking
    # ["test"]=0
)
