CC ?= cc

LANETK_C_DIR ?= ../LaneTK/src-c

SRC := \
	lib/toml.c \
	lib/conf.c \
	lib/gen.c \
	lib/sampler.c \
	lib/supervise.c \
	lib/laned.c

TK_SRC := $(LANETK_C_DIR)/lib/log.c $(LANETK_C_DIR)/lib/strbuf.c

CFLAGS ?= -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -fanalyzer \
	-fstack-protector-strong -D_FORTIFY_SOURCE=2
PANGO_CFLAGS := $(shell pkg-config --cflags glib-2.0)
PANGO_LIBS := $(shell pkg-config --libs glib-2.0)
SAN := -fsanitize=address,undefined
INC := -Iinclude -I$(LANETK_C_DIR)/include
LDLIBS := $(PANGO_LIBS)

BINS := build/test_conf build/test_sampler build/test_supervise build/laned build/lane-gen build/soak build/test_reload build/test_dbus build/test_powerd build/lane-powerd build/test_polkit build/lane-polkit-agent build/test_desktop build/lane-desktop build/lane-clipd

TK_FULL_SRC := $(wildcard $(LANETK_C_DIR)/lib/*.c)
TK_LIBS := $(shell pkg-config --libs pangocairo) -lxcb -lxcb-icccm -lxkbcommon -ldl -lpthread -lm
TK_CFLAGS := $(shell pkg-config --cflags pangocairo)

all: $(BINS)

build/test_conf: tests/test_conf.c $(SRC) $(TK_SRC) $(wildcard include/lane/*.h) $(LANETK_C_DIR)/include/lane/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< $(SRC) $(TK_SRC) $(LDLIBS) -o $@

build/test_sampler: tests/test_sampler.c lib/toml.c lib/conf.c lib/gen.c lib/sampler.c $(TK_SRC) $(LANETK_C_DIR)/include/lane/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< lib/toml.c lib/conf.c lib/gen.c lib/sampler.c $(TK_SRC) $(LDLIBS) -o $@

build/test_dbus: tests/test_dbus.c lib/dbus.c include/lane/dbus.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< -o $@

build/test_powerd: tests/test_powerd.c lib/powerd.c lib/dbus.c include/lane/powerd.h include/lane/dbus.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) tests/test_powerd.c lib/powerd.c -o $@

build/lane-powerd: tools/lane_powerd_main.c lib/powerd.c lib/dbus.c include/lane/powerd.h include/lane/dbus.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/powerd.c lib/dbus.c -o $@

build/test_polkit: tests/test_polkit.c lib/polkit_agent.c lib/dbus.c include/lane/polkit_agent.h include/lane/dbus.h $(TK_FULL_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(TK_CFLAGS) $(PANGO_CFLAGS) $(INC) $< lib/polkit_agent.c lib/dbus.c $(TK_FULL_SRC) $(TK_LIBS) -o $@

build/lane-polkit-agent: tools/lane_polkit_agent_main.c lib/polkit_agent.c lib/dbus.c include/lane/polkit_agent.h $(TK_FULL_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(TK_CFLAGS) $(PANGO_CFLAGS) $(INC) $< lib/polkit_agent.c lib/dbus.c $(TK_FULL_SRC) $(TK_LIBS) -o $@

build/test_desktop: tests/test_desktop.c lib/desktop.c include/lane/desktop.h $(TK_FULL_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(TK_CFLAGS) $(INC) $< lib/desktop.c $(TK_FULL_SRC) $(TK_LIBS) -o $@

build/lane-desktop: tools/lane_desktop_main.c lib/desktop.c include/lane/desktop.h $(TK_FULL_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(TK_CFLAGS) $(INC) $< lib/desktop.c $(TK_FULL_SRC) $(TK_LIBS) -o $@

build/lane-clipd: tools/lane_clipd_main.c $(TK_FULL_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(TK_CFLAGS) $(INC) $< $(TK_FULL_SRC) $(TK_LIBS) -o $@

build/test_supervise: tests/test_supervise.c lib/supervise.c $(LANETK_C_DIR)/lib/log.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/supervise.c $(LANETK_C_DIR)/lib/log.c -o $@

build/laned: tools/laned_main.c lib/toml.c lib/conf.c lib/supervise.c lib/laned.c $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< lib/toml.c lib/conf.c lib/supervise.c lib/laned.c $(TK_SRC) $(LDLIBS) -o $@

build/test_reload: tests/test_reload.c lib/toml.c lib/conf.c lib/supervise.c lib/laned.c $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< lib/toml.c lib/conf.c lib/supervise.c lib/laned.c $(TK_SRC) $(LDLIBS) -o $@

build/soak: tools/soak.c lib/supervise.c $(LANETK_C_DIR)/lib/log.c
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(INC) $< lib/supervise.c $(LANETK_C_DIR)/lib/log.c -o $@

build/lane-gen: tools/lane_gen_main.c lib/toml.c lib/conf.c lib/gen.c $(TK_SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) $(SAN) $(PANGO_CFLAGS) $(INC) $< lib/toml.c lib/conf.c lib/gen.c $(TK_SRC) $(LDLIBS) -o $@

test: all
	./build/test_conf
	./tests/test_xfe_config.sh
	./build/test_sampler
	./build/test_dbus
	./build/test_powerd
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_polkit
	ASAN_OPTIONS=detect_leaks=0 xvfb-run -a ./build/test_desktop
	./build/test_supervise
	./build/soak 3000
	./build/test_reload
	@printf '[palette]\nbg = "#101216"\nfg = "#dddddd"\naccent = "#6aa84f"\nfont = "DejaVu Sans 10"\n\n[session]\nwm = "bspwm"\n' > /tmp/lane-smoke.toml
	./build/lane-gen /tmp/lane-smoke.toml tint2 | head -3
	./build/lane-gen /tmp/lane-smoke.toml rofi | head -3

clean:
	rm -rf build

.PHONY: all test clean
