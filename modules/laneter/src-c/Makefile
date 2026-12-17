CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

SRC := lib/vterm.c lib/termui.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include
UI_LIBS := -lvterm -lxcb $(PANGO_LIBS) -lxkbcommon

BINS := build/test_vterm build/smoke_pty build/laneter

all: $(BINS)

build/laneter: tools/laneter_main.c $(SRC) $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) $(TK_SRC) \
		$(UI_LIBS) -o $@

build/test_vterm: tests/test_vterm.c lib/vterm.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/vterm.c -lvterm -o $@

build/smoke_pty: tools/smoke_pty.c lib/vterm.c $(LANETK_C_DIR)/lib/log.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/vterm.c $(LANETK_C_DIR)/lib/log.c \
		-lvterm -o $@

test: all
	./build/test_vterm
	./build/smoke_pty
	@if command -v xvfb-run >/dev/null 2>&1; then \
		rc=0; \
		xvfb-run -a timeout 6 ./build/laneter -shell /bin/sh \
			-geometry=640x400 || rc=$$?; \
		if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
			echo "laneter UI vivo en Xvfb (rc=$$rc)"; \
		else \
			echo "FALLA laneter UI (rc=$$rc)"; exit 1; \
		fi; \
	else \
		echo "SKIP laneter UI (sin Xvfb)"; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
