#!/bin/bash

# Known benchmark failures, keyed "<target>:<mode>:<benchmark>" where
# mode is "unopt" or "opt". run.sh exits non-zero on any failure not
# listed here, and on any listed entry that now passes (remove it).
declare -A xfail=(
    # peephole mem-to-mem moves / lost operand size
    ["amd64:opt:typedef"]=1
    ["amd64:opt:copy"]=1
    ["amd64:opt:fn"]=1
    ["amd64:opt:real_compound_exp_all"]=1
    ["amd64:opt:scope_assign"]=1
    ["amd64:opt:lambda"]=1
    # rep/cld/push not implemented
    ["riscv:unopt:copy"]=1
    ["riscv:opt:copy"]=1
    # real division emits integer div
    ["riscv:unopt:real_compound_exp_all"]=1
    ["riscv:opt:real_compound_exp_all"]=1
)
