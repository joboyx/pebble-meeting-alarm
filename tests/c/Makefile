# Host unit tests for the pure C modules: compiled with the system C compiler
# against the real src/c files, no Pebble SDK. Run from the repo root with
# `npm run test:c`, or `make -C tests/c`.

CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O0 -g
SRC := ../../src/c
OUT := build

.PHONY: test clean

test: $(OUT)/plan_test $(OUT)/pattern_test $(OUT)/ui_test
	./$(OUT)/plan_test
	./$(OUT)/pattern_test
	./$(OUT)/ui_test

$(OUT)/plan_test: plan_test.c $(SRC)/plan.c $(SRC)/plan.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -I$(SRC) -o $@ plan_test.c $(SRC)/plan.c

$(OUT)/pattern_test: pattern_test.c $(SRC)/pattern.c $(SRC)/pattern.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -I$(SRC) -o $@ pattern_test.c $(SRC)/pattern.c

$(OUT)/ui_test: ui_test.c $(SRC)/ui_logic.c $(SRC)/ui_logic.h $(SRC)/pattern.c $(SRC)/pattern.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -I$(SRC) -o $@ ui_test.c $(SRC)/ui_logic.c $(SRC)/pattern.c

clean:
	rm -rf $(OUT)
