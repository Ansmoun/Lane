CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c
CORE_DIR ?= ../../../c

SRC := lib/control.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include -I$(CORE_DIR)/include
UI_LIBS := -lxcb $(PANGO_LIBS) -lxkbcommon

BINS := build/lane-control build/test_control build/test_hardware

all: $(BINS)

build/lane-control: tools/lane_control_main.c $(SRC) lib/hardware.c \
		$(TK_SRC) $(LANETK_C_DIR)/lib/screens.c \
		$(CORE_DIR)/lib/toml.c $(CORE_DIR)/lib/conf.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) lib/hardware.c \
		$(TK_SRC) $(LANETK_C_DIR)/lib/screens.c \
		$(CORE_DIR)/lib/toml.c $(CORE_DIR)/lib/conf.c \
		$(UI_LIBS) -o $@

build/test_hardware: tests/test_hardware.c lib/hardware.c \
		include/lane/hardware.h $(LANETK_C_DIR)/lib/screens.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/hardware.c \
		$(LANETK_C_DIR)/lib/screens.c -o $@

build/test_control: tests/test_control.c lib/control.c \
		$(CORE_DIR)/lib/toml.c $(CORE_DIR)/lib/conf.c \
		$(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/strbuf.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/control.c \
		$(CORE_DIR)/lib/toml.c $(CORE_DIR)/lib/conf.c \
		$(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/strbuf.c -o $@

test: all
	./build/test_hardware
	./build/test_control
	@printf '[palette]\nbg = "#0a0c10"\nfg = "#e6e6e6"\nfont = "Noto Sans 11"\n' \
		> /tmp/lane_control_test.toml
	@rc=0; ASAN_OPTIONS=detect_leaks=0 xvfb-run -a timeout 10 \
		./build/lane-control -config /tmp/lane_control_test.toml \
		-gen-dir /tmp/lane_control_gen || rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
		echo "lane-control UI vivo en Xvfb (rc=$$rc)"; \
	else \
		echo "FALLA lane-control (rc=$$rc)"; exit 1; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
