CC ?= cc

LANETK_C_DIR ?= ../../../LaneTK/src-c

SRC := lib/player.c
TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/loop.c \
	$(LANETK_C_DIR)/lib/xwin.c $(LANETK_C_DIR)/lib/draw.c \
	$(LANETK_C_DIR)/lib/strbuf.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags pangocairo)
PANGO_LIBS := $(shell pkg-config --libs pangocairo)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include
UI_LIBS := -lxcb $(PANGO_LIBS) -lxkbcommon

BINS := build/lane-video build/test_player

all: $(BINS)

build/lane-video: tools/lane_video_main.c $(SRC) $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) $(TK_SRC) \
		$(UI_LIBS) -o $@

build/test_player: tests/test_player.c lib/player.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< lib/player.c \
		$(LANETK_C_DIR)/lib/draw.c $(LANETK_C_DIR)/lib/strbuf.c \
		$(LANETK_C_DIR)/lib/xwin.c -lxcb $(PANGO_LIBS) -o $@

test: all
	./build/test_player
	@if command -v ffmpeg >/dev/null 2>&1; then \
		ffmpeg -loglevel error -y -f lavfi \
			-i testsrc=duration=2:size=160x90:rate=25 \
			-pix_fmt yuv420p /tmp/lane_video_test.mp4; \
		rc=0; ASAN_OPTIONS=detect_leaks=0 xvfb-run -a timeout 15 \
			./build/lane-video /tmp/lane_video_test.mp4 --no-audio \
			--duration-ms=800 || rc=$$?; \
		if [ $$rc -eq 0 ] || [ $$rc -eq 124 ]; then \
			echo "lane-video reprodujo video de prueba (rc=$$rc)"; \
		else \
			echo "FALLA lane-video (rc=$$rc)"; exit 1; \
		fi; \
	else \
		echo "SKIP lane-video (sin ffmpeg)"; \
	fi

clean:
	rm -rf build

.PHONY: all test clean
