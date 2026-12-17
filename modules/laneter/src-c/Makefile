CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

SRC := lib/vterm.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include

BINS := build/test_vterm build/smoke_pty

all: $(BINS)

build/test_vterm: tests/test_vterm.c $(SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< $(SRC) -lvterm -o $@

build/smoke_pty: tools/smoke_pty.c $(SRC) $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< $(SRC) $(TK_SRC) -lvterm -o $@

test: all
	./build/test_vterm
	./build/smoke_pty

clean:
	rm -rf build

.PHONY: all test clean
