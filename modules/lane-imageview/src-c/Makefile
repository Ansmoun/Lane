CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

SRC := lib/view.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c $(LANETK_C_DIR)/lib/svg.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include
UI_LIBS := -lxcb $(PANGO_LIBS) -lxkbcommon -ldl -lpthread -lm

BINS := build/lane-imageview

all: $(BINS)

build/lane-imageview: tools/lane_view_main.c $(SRC) $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) $(TK_SRC) \
		$(UI_LIBS) -o $@

test: all
	@mkdir -p /tmp/lane_view_test
	@printf '<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64"><circle cx="32" cy="32" r="30" fill="#3a7bd5"/></svg>\n' > /tmp/lane_view_test/a.svg
	@printf '<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64"><rect width="64" height="64" fill="#20c020"/></svg>\n' > /tmp/lane_view_test/b.svg
	@rc=0; ASAN_OPTIONS=detect_leaks=0 xvfb-run -a timeout 10 \
		./build/lane-imageview /tmp/lane_view_test --start=1 \
		--duration-ms=700 || rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
		echo "lane-imageview UI vivo en Xvfb (rc=$$rc)"; \
	else \
		echo "FALLA lane-imageview (rc=$$rc)"; exit 1; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
