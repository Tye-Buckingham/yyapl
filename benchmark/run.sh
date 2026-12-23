#!/usr/bin/env bash

source ./benchmark/tests.sh
source ./benchmark/xfail.sh

RISCV_PREFIX="${RISCV_PREFIX:-riscv64-unknown-elf-}"

retcode=0

echo "$1"  # sanitiser
echo "$2"  # profiler
echo "$3"  # target

if [[ "$1" != "none" ]] && [[ "$2" != "none" ]]; then
    exit 1
fi

passed=()
failed=()
mem=()

for dir in "${!benchmarks[@]}"; do
    echo "Testing $dir"
    file="./benchmark/${dir}/${dir}.yyapl"
    echo "Found file $file"
    base=$(basename "$file")
    base="${base%%.*}"

    if [[ "$2" == "callgrind" ]]; then
        cmd=(valgrind)
        opts=(--tool=callgrind --callgrind-out-file="./out/${base}_callgrind.out" ./yyapl)
    elif [[ "$1" == "valgrind" ]]; then
        cmd=(valgrind)
        opts=(--leak-check=full --track-origins=yes --error-exitcode=1 ./yyapl)
    else
        cmd=(./yyapl)
        opts=()
    fi

    "${cmd[@]}" "${opts[@]}" --in "$file" --interface_dirs "./benchmark/${dir}" --compile --target "$3" > "./out/$base.val"

    if [[ $? -ne 0 ]]; then
	mem+=("$base")
    else
	rm "./out/$base.val"
    fi

    if [[ "$2" == "gprof" ]]; then
        gprof "${cmd[@]}" gmon.out > "./out/${base}_gprof-report.txt"
    fi

    rm -f debug debug.o
    if [[ "$3" == "amd64" ]]; then
	as "./out/$base.s" -o debug.o; ld debug.o -o debug; ./debug
    elif [[ "$3" == "riscv" ]]; then
	${RISCV_PREFIX}as "./out/$base.s" -o ./debug.o; ${RISCV_PREFIX}ld ./debug.o -o ./debug; qemu-riscv64 ./debug
    fi
    retcode=$?
    expected=${benchmarks[$base]}
    mv "./out/$base.s" "./out/$base.s.unopt"
    if [ "$retcode" -eq "$expected" ]; then
	passed+=("$base")
    else
	failed+=("$base")
    fi
done

opt_passed=()
opt_failed=()
opt_mem=()

for dir in "${!benchmarks[@]}"; do
    echo "Testing $dir"
    file="./benchmark/${dir}/${dir}.yyapl"
    echo "Found file $file"
    base=$(basename "$file")
    base="${base%%.*}"

    if [[ "$2" == "callgrind" ]]; then
        cmd=(valgrind)
        opts=(--tool=callgrind --callgrind-out-file="./out/${base}_callgrind.out" ./yyapl)
    elif [[ "$1" == "valgrind" ]]; then
        cmd=(valgrind)
        opts=(--leak-check=full --track-origins=yes --error-exitcode=1 ./yyapl)
    else
        cmd=(./yyapl)
        opts=()
    fi
    echo "./benchmark/${dir}/"
    "${cmd[@]}" "${opts[@]}" --in "$file" --interface_dirs "./benchmark/${dir}/" --compile --optimise 1 --target "$3" > "./out/$base.val"

    if [[ $? -ne 0 ]]; then
	opt_mem+=("$base")
    else
	rm "./out/$base.val"
    fi

    if [[ "$2" == "gprof" ]]; then
        gprof "${cmd[@]}" gmon.out > "./out/${base}_gprof-report.txt"
    fi

    rm -f debug debug.o
    if [[ "$3" == "amd64" ]]; then
	as "./out/$base.s" -o debug.o; ld debug.o -o debug; ./debug
    elif [[ "$3" == "riscv" ]]; then
	${RISCV_PREFIX}as "./out/$base.s" -o ./debug.o; ${RISCV_PREFIX}ld ./debug.o -o ./debug; qemu-riscv64 ./debug
    fi
    retcode=$?
    expected=${benchmarks[$base]}
    mv "./out/$base.s" "./out/$base.s.opt"
    if [ "$retcode" -eq "$expected" ]; then
	opt_passed+=("$base")
    else
	if command -v diffoscope > /dev/null; then
	    diffoscope "./out/$base.s.unopt" "./out/$base.s.opt"
	fi
	opt_failed+=("$base")
    fi
done

echo "====================="
echo "       SUMMARY       "
echo "====================="

echo "PASSED: ${#passed[@]}"
for f in "${passed[@]}"; do
    echo "    * $f"
done

echo "FAILED: ${#failed[@]}"
for f in "${failed[@]}"; do
    echo "    * $f"
done

echo "====================="
echo "       SUMMARY       "
echo "====================="

echo "PASSED: ${#opt_passed[@]}"
for f in "${opt_passed[@]}"; do
    echo "    * $f"
done

echo "FAILED: ${#opt_failed[@]}"
for f in "${opt_failed[@]}"; do
    echo "    * $f"
done

echo "====================="
echo "       MEMORY       "
echo "====================="

echo "UN OPT: ${#mem[@]}"
for f in "${mem[@]}"; do
    echo "    * $f"
done

echo "OPT: ${#opt_mem[@]}"
for f in "${opt_mem[@]}"; do
    echo "    * $f"
done

# === CI status ===
status=0

target=$3

echo "====================="
echo "      UNEXPECTED     "
echo "====================="

# check <mode> <name>... : names are the failures for that mode
check() {
    local mode=$1; shift
    local -A failed_set=()
    local f key
    for f in "$@"; do
	failed_set[$f]=1
	if [[ -z "${xfail[$target:$mode:$f]}" ]]; then
	    echo "FAIL  ($mode) $f"
	    status=1
	fi
    done
    for key in "${!xfail[@]}"; do
	[[ "$key" == "$target:$mode:"* ]] || continue
	f=${key#"$target:$mode:"}
	if [[ -z "${failed_set[$f]}" ]]; then
	    echo "XPASS ($mode) $f  (remove from benchmark/xfail.sh)"
	    status=1
	fi
    done
}

check unopt "${failed[@]}"
check opt "${opt_failed[@]}"

# compiler errors / valgrind reports are never expected
for f in "${mem[@]}" "${opt_mem[@]}"; do
    echo "MEM   $f"
    status=1
done

exit $status
