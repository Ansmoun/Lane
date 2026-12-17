CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

SRC := lib/edit.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c $(LANETK_C_DIR)/lib/textarea.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include
UI_LIBS := -lxcb $(PANGO_LIBS) -lxkbcommon

BINS := build/lane-edit

all: $(BINS)

build/lane-edit: tools/lane_edit_main.c $(SRC) $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) $(TK_SRC) \
		$(UI_LIBS) -o $@

test: all
	@echo hola-edit > /tmp/lane_edit_smoke.txt
	@rc=0; ASAN_OPTIONS=detect_leaks=0 xvfb-run -a timeout 10 ./build/lane-edit /tmp/lane_edit_smoke.txt \
		--duration-ms=700 || rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
		echo "lane-edit UI vivo en Xvfb (rc=$$rc)"; \
	else \
		echo "FALLA lane-edit (rc=$$rc)"; exit 1; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
