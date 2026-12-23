# Compiler and tools
ifeq ($(origin CC),default)
CC      := gcc-14
endif
GCOV    ?= /usr/bin/gcov-14
LEX     := flex
YACC    := bison
H_DIRS  := $(shell find inc -type f -name '*.h' -exec dirname {} \; | sort -u)
CFLAGS  := -D_POSIX_C_SOURCE -O0 -std=c23 -g -Wall -Wextra \
		$(foreach d,$(H_DIRS),-I$d) \
		-Isrc/build
ZIG_H   := $(foreach d,$(H_DIRS),-I$d)
LDFLAGS :=
RUST_LDFLAGS := -lpthread -ldl -lm
LFLAGS  :=
YFLAGS  := -d -v -Wcounterexamples

SANITIZER ?= none

ifeq ($(SANITIZER),asan)
    CFLAGS += -fsanitize=address
    LDFLAGS += -fsanitize=address
endif

ifeq ($(SANITIZER),lsan)
    CFLAGS += -fsanitize=leak
    LDFLAGS += -fsanitize=leak
endif

ifeq ($(SANITIZER),ubsan)
    CFLAGS += -fsanitize=undefined
    LDFLAGS += -fsanitize=undefined
endif

PROFILER ?= none

ifeq ($(PROFILER),gprof)
	CFLAGS += -pg
	LDFLAGS += -pg
endif

EF ?= none

ifneq ($(EF),none)
	LDFLAGS += -lefence
endif

BACKEND ?= amd64

COMPILER_BIN  := compiler
ASSEMBLER_BIN := assembler
LINKER_BIN    := linker
LOADER_BIN    := loader

SRC_DIR       := src
INC_DIR       := inc
TEST_DIR      := test
BUILD_DIR     := build
BENCH_DIR     := benchmark
SRC_BUILD     := $(SRC_DIR)/$(BUILD_DIR)

COMP_GRAMMAR_DIR  := src/compiler/grammar
AMD64_GRAMMAR_DIR := src/assembler/target/amd64/grammar

# Directories
UTILS_SRCS     := $(shell find $(SRC_DIR)/utils     -name '*.c')
COMPILER_SRCS  := $(shell find $(SRC_DIR)/compiler  -name '*.c')
ASSEMBLER_SRCS := $(shell find $(SRC_DIR)/assembler -name '*.c')
LINKER_SRCS    := $(shell find $(SRC_DIR)/linker    -name '*.c')
LOADER_SRCS    := $(shell find $(SRC_DIR)/loader    -name '*.c')

UTILS_OBJS     := $(patsubst $(SRC_DIR)/%.c,$(SRC_BUILD)/%.o,$(UTILS_SRCS))
COMPILER_OBJS  := $(patsubst $(SRC_DIR)/%.c,$(SRC_BUILD)/%.o,$(COMPILER_SRCS))
ASSEMBLER_OBJS := $(patsubst $(SRC_DIR)/%.c,$(SRC_BUILD)/%.o,$(ASSEMBLER_SRCS))
LINKER_OBJS    := $(patsubst $(SRC_DIR)/%.c,$(SRC_BUILD)/%.o,$(LINKER_SRCS))
LOADER_OBJS    := $(patsubst $(SRC_DIR)/%.c,$(SRC_BUILD)/%.o,$(LOADER_SRCS))

# Rust
RUST_OBJDUMP_DIR := objdump
RUST_TARGET_DIR  := $(RUST_OBJDUMP_DIR)/target/release
RUST_OBJDUMP_LIB := $(RUST_TARGET_DIR)/libobjdump.a
RUST_INCLUDE_DIR := $(RUST_OBJDUMP_DIR)/include
CFLAGS += -I$(RUST_INCLUDE_DIR)

## Arm lib
RUST_TARGET_DIR  := $(SRC_BUILD)
RUST_ARM_LIB     := $(RUST_TARGET_DIR)/c_arm.a

# zig
ZIG_RISCV_DIR    := $(SRC_BUILD)
ZIG_RISCV_LIB    := $(ZIG_RISCV_DIR)/c_riscv.a
ZIG_RISCV_HEADER := $(ZIG_RISCV_DIR)/c_riscv.h
ZIG_INCLUDE_DIR := $(ZIG_RISCV_DIR)
ZIG_TAC_BINDINGS := $(ZIG_RISCV_DIR)/tac_c.zig
CFLAGS += -I$(ZIG_INCLUDE_DIR)

# Terms header
TERMS_DIR    := inc/compiler/terms
TERMS_HEADER := inc/compiler/terms/terms.h
TERMS_FILES  := $(wildcard $(TERMS_DIR)/*.h)

# Builtins header
BUILTINS_DIR    := inc/compiler/builtins
BUILTINS_HEADER := inc/compiler/builtins/builtins.h
BUILTINS_FILES  := $(wildcard $(BUILTINS_DIR)/*.h)

MAIN_SRC := yyapl.c
MAIN_OBJ := $(SRC_BUILD)/yyapl.o

GEN_SRCS    := $(SRC_BUILD)/lex.comp.c $(SRC_BUILD)/comp.tab.c \
		 $(SRC_BUILD)/lex.amd64.c $(SRC_BUILD)/amd64.tab.c
GEN_OBJS    := $(GEN_SRCS:$(SRC_BUILD)/%.c=$(SRC_BUILD)/%.o)

OBJS        := $(SRC_OBJS) $(GEN_OBJS)

BENCHMARKS  := $(shell find $(BENCH_DIR) -name '*.yyapl')

# Tests
UNITY_DIR    ?= test/unity
UNITY_SRC    := $(UNITY_DIR)/unity.c
TEST_MODULES := $(SRC_OBJS) $(UTILS_OBJS) $(COMPILER_OBJS) $(ASSEMBLER_OBJS) $(LINKER_OBJS) $(LOADER_OBJS)
TEST_MOCKS   := build/mock.o
TEST_OBJS    := build/unit.o build/t_type_checker.o build/t_hash_table.o build/unity.o
UNIT_FLAGS   := -DUNIT_TEST -I$(UNITY_DIR) -Itest/mock

# Targets
TARGET        := yyapl
TEST_TARGET   := test_runner
BENCH_TARGET  := benchmark_runner

# Default rule
all: $(COMPILER_BIN) $(ASSEMBLER_BIN) $(LINKER_BIN) $(LOADER_BIN) $(TARGET) $(TEST_TARGET)

$(TEST_TARGET): CFLAGS += -fprofile-arcs -ftest-coverage -DUNIT_TEST -I$(UNITY_DIR) -Itest
$(TEST_TARGET): LDFLAGS += -lgcov

# Add unity.o to test runner
$(TEST_TARGET): $(TEST_MOCKS) $(TEST_MODULES) $(MODULE_OBJS) $(TEST_OBJS) \
		$(RUST_ARM_LIB) $(ZIG_RISCV_LIB)
	$(MAKE) clean_gen
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)
	@echo Running tests...
	@valgrind --leak-check=full --track-origins=yes --error-exitcode=1 ./$(TEST_TARGET)
	@lcov --gcov-tool $(GCOV) --capture --directory . --output-file coverage.info
	@lcov --gcov-tool $(GCOV) --remove coverage.info 'test/*'  --output-file coverage_filtered.info
	@genhtml coverage_filtered.info --output-directory ./coverage_report

# Compile Unity itself
$(BUILD_DIR)/unity.o: $(UNITY_SRC) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Compiler each program
$(COMPILER_BIN): $(SRC_BUILD)/lex.comp.c \
		 $(SRC_BUILD)/comp.tab.c $(SRC_BUILD)/comp.tab.h $(SRC_BUILD)/comp.output \
		 $(UTILS_OBJS) $(COMPILER_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(ASSEMBLER_BIN): $(SRC_BUILD)/lex.amd64.c \
		  $(SRC_BUILD)/amd64.tab.c $(SRC_BUILD)/amd64.tab.h $(SRC_BUILD)/amd64.output \
		  $(UTILS_OBJS) $(ASSEMBLER_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(LINKER_BIN): $(LINKER_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(LOADER_BIN): $(LOADER_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(RUST_OBJDUMP_LIB):
	cd $(RUST_OBJDUMP_DIR) && cargo build --release

RUST_ARM_SRCS := $(wildcard ./src/compiler/target/arm/*.rs)

$(RUST_ARM_LIB): $(RUST_ARM_SRCS)
	rustc --edition 2024 --crate-type staticlib ./src/compiler/target/arm/c_arm.rs -O -o $(RUST_ARM_LIB)

test_arm: $(RUST_ARM_SRCS) | $(SRC_BUILD)
	rustc --edition 2024 --test ./src/compiler/target/arm/c_arm.rs -o $(SRC_BUILD)/c_arm_test
	$(SRC_BUILD)/c_arm_test

$(ZIG_TAC_BINDINGS): inc/compiler/intermediate/tac.h | $(SRC_BUILD)
	zig translate-c -lc $(ZIG_H) inc/compiler/intermediate/tac.h > $@

$(ZIG_RISCV_LIB): $(ZIG_TAC_BINDINGS)
	zig build-obj \
		$(ZIG_H) -femit-h=$(ZIG_RISCV_HEADER) -femit-bin=$(ZIG_RISCV_LIB) \
		-lc -static -target native-native -fno-strip -O Debug \
		--dep c -Mroot=./src/compiler/target/riscv/c_riscv.zig -Mc=$(ZIG_TAC_BINDINGS)

# Link main program
$(TARGET): $(OBJS) $(GEN_OBJS) $(MAIN_OBJ) $(UTILS_OBJS) \
           $(COMPILER_OBJS) $(ASSEMBLER_OBJS) $(LINKER_OBJS) $(LOADER_OBJS) \
           $(RUST_OBJDUMP_LIB) $(RUST_ARM_LIB) $(ZIG_RISCV_LIB)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS) $(RUST_LDFLAGS)

$(BENCH_TARGET): $(TARGET)
	@echo Running benchmarks...
	@./benchmark/run.sh $(SANITIZER) $(PROFILER) $(BACKEND)

# === Header File Generation ===
$(TERMS_HEADER): $(TERMS_FILE)
	@echo "#ifndef TERMS_H" > $@
	@echo "#define TERMS_H" >> $@
	@echo "" >> $@
	@for f in $(notdir $(TERMS_FILES)); do \
		echo "#include \"$$f\"" >> $@; \
	done
	@echo "" >> $@
	@echo "#endif /* TERMS_H */" >> $@

$(BUILTINS_HEADER): $(BUILTINS_FILE)
	@echo "#ifndef BUILTINS_H" > $@
	@echo "#define BUILTINS_H" >> $@
	@echo "" >> $@
	@for f in $(notdir $(BUILTINS_FILES)); do \
		echo "#include \"$$f\"" >> $@; \
	done
	@echo "" >> $@
	@echo "#endif /* BUILTINS_H */" >> $@

# === Compiler Lex & Yacc rules ===
$(SRC_BUILD)/comp.tab.c $(SRC_BUILD)/comp.tab.h $(SRC_BUILD)/comp.output: $(COMP_GRAMMAR_DIR)/parser.grm | $(SRC_BUILD)
	$(YACC) $(YFLAGS) -o $(SRC_BUILD)/comp.tab.c $<

$(SRC_BUILD)/lex.comp.c: $(COMP_GRAMMAR_DIR)/lexer.lex $(SRC_BUILD)/comp.tab.h | $(SRC_BUILD)
	$(LEX) $(LFLAGS) -o $@ $<

# === Assembler Lex & Yacc rules ===
$(SRC_BUILD)/amd64.tab.c $(SRC_BUILD)/amd64.tab.h $(SRC_BUILD)/amd64.output: $(AMD64_GRAMMAR_DIR)/parser.grm | $(SRC_BUILD)
	$(YACC) $(YFLAGS) -o $(SRC_BUILD)/amd64.tab.c $<

$(SRC_BUILD)/lex.amd64.c: $(AMD64_GRAMMAR_DIR)/lexer.lex $(SRC_BUILD)/amd64.tab.h | $(SRC_BUILD)
	$(LEX) $(LFLAGS) -o $@ $<

# === Compilation rules ===
$(SRC_BUILD)/yyapl.o: yyapl.c | $(SRC_BUILD)
	$(CC) $(CFLAGS) -Werror -c $< -o $@

$(SRC_BUILD)/%.o: $(SRC_DIR)/%.c $(SRC_BUILD)/comp.tab.h $(SRC_BUILD)/amd64.tab.h | $(SRC_BUILD)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Werror -c $< -o $@

$(SRC_BUILD)/%.o: $(SRC_BUILD)/%.c | $(SRC_BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(TEST_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# === Ensure build dirs exist ===
$(BUILD_DIR) $(SRC_BUILD):
	mkdir -p $@

# === Clean ===
clean:
	rm -rf $(BUILD_DIR) $(SRC_BUILD) \
	       $(SRC_BUILD)/lex.comp.c $(SRC_BUILD)/comp.tab.c $(SRC_BUILD)/comp.tab.h \
	       $(SRC_BUILD)/lex.amd64.c $(SRC_BUILD)/amd64.tab.c $(SRC_BUILD)/amd64.tab.h \
	       $(TARGET) $(TEST_TARGET) $(ZIG_RISCV_LIB) $(ZIG_RISCV_HEADER) $(ZIG_TAC_BINDINGS) \
	       $(OBJS) $(TEST_OBJS)
	cd $(RUST_OBJDUMP_DIR) && cargo clean
clean_gen:
	rm -f $(SRC_BUILD)/comp.tab.c $(SRC_BUILD)/comp.tab.h $(SRC_BUILD)/comp.tab.o $(SRC_BUILD)/comp.output
	rm -f $(SRC_BUILD)/amd64.tab.c $(SRC_BUILD)/amd64.tab.h $(SRC_BUILD)/amd64.tab.o $(SRC_BUILD)/amd64.output

# === Format and lint checks ===
lint:
	zig fmt --check src/compiler/target/riscv
	rustfmt --edition 2024 --check src/compiler/target/arm/*.rs $(RUST_OBJDUMP_DIR)/src/*.rs
	shellcheck -x -S warning benchmark/run.sh

.PHONY: all clean test_arm lint
