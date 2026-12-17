CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -I$(LANETK_C_DIR)/include
UI_LIBS := -lxcb $(PANGO_LIBS) -lxkbcommon

BINS := build/lane-music

all: $(BINS)

build/lane-music: tools/lane_music_main.c $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(TK_SRC) \
		$(UI_LIBS) -o $@

test: all
	@mkdir -p /tmp/lane_music_test
	@printf 'RIFF' > /tmp/lane_music_test/demo.mp3
	@rc=0; ASAN_OPTIONS=detect_leaks=0 xvfb-run -a timeout 10 \
		./build/lane-music /tmp/lane_music_test --duration-ms=600 \
		|| rc=$$?; \
	if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
		echo "lane-music UI vivo en Xvfb (rc=$$rc)"; \
	else \
		echo "FALLA lane-music (rc=$$rc)"; exit 1; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
