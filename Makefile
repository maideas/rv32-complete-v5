# Makefile for the RV32 reference model and its test suite.
# All build artifacts go into build/ (see AGENTS.md).

BUILD    := build
CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -fsanitize=undefined -I.
OPTFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -fsanitize=address,undefined -I.
HEADERS  := $(wildcard *.hpp)

.PHONY: all test test-opt test-all clean

all: $(BUILD)/test_riscv

$(BUILD)/test_riscv: test_riscv_model.cpp $(HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) $< -o $@

$(BUILD)/test_riscv_opt: test_riscv_model.cpp $(HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(OPTFLAGS) $< -o $@

test: $(BUILD)/test_riscv
	./$(BUILD)/test_riscv

test-opt: $(BUILD)/test_riscv_opt
	./$(BUILD)/test_riscv_opt

test-all: test test-opt

clean:
	rm -rf $(BUILD)
