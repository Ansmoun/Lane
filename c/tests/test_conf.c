#include "lane/conf.h"
#include "lane/gen.h"
#include "lane/strbuf.h"
#include "lane/toml.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static const char *CONF =
    "# comentario\n"
    "[palette]\n"
    "bg = \"#0a0c10\"   # inline\n"
    "fg = \"#eeeeee\"\n"
    "accent = \"#ff9900\"\n"
    "font = \"Noto Sans 11\"\n"
    "font_small = \"Noto Sans 9\"\n"
    "font_mono = \"Noto Sans Mono 11\"\n"
    "bg_card = \"#0a0c10\"\n"
    "bg_focus = \"#151922\"\n"
    "bg_sidebar = \"#050608\"\n"
    "fg_on_color = \"#0a0c10\"\n"
    "urgent = \"#cc241d\"\n"
    "muted = \"#928374\"\n"
    "separator = \"#504945\"\n"
    "\n"
    "[telemetry]\n"
    "battery = \"#83a598\"\n"
    "\n"
    "[bar]\n"
    "height = 30\n"
    "width = 100\n"
    "\n"
    "[launcher]\n"
    "size = 520\n"
    "\n"
    "[[modules]]\n"
    "name = \"bar\"\n"
    "cmd = \"tint2 -c /tmp/gen.tint2rc\"\n"
    "respawn = true\n"
    "\n"
    "[[modules]]\n"
    "name = \"once\"\n"
    "cmd = \"true\"\n"
    "respawn = false\n";

static void test_toml(void)
{
    lane_toml *t = lane_toml_parse(CONF);
    CHECK(t != NULL);
    CHECK(strcmp(lane_toml_str(t, "palette", "bg", "?"), "#0a0c10") == 0);
    CHECK(strcmp(lane_toml_str(t, "palette", "font", "?"), "Noto Sans 11") == 0);
    CHECK(lane_toml_int(t, "bar", "height", 0) == 30);
    CHECK(lane_toml_int(t, "launcher", "size", 0) == 520);
    CHECK(lane_toml_int(t, "bar", "missing", 42) == 42);
    CHECK(strcmp(lane_toml_str(t, "nope", "no", "def"), "def") == 0);
    lane_toml_free(t);

    lane_toml *bad = lane_toml_parse("[x\nsin cerrar");
    CHECK(bad == NULL);
    lane_toml *bad2 = lane_toml_parse("clave sin valor");
    CHECK(bad2 == NULL);
    lane_toml *empty = lane_toml_parse("");
    CHECK(empty != NULL);
    lane_toml_free(empty);
}

static void test_arr(void)
{
    lane_toml *t = lane_toml_parse(CONF);
    CHECK(t != NULL);
    CHECK(lane_toml_arr_count(t, "modules") == 2);
    CHECK(strcmp(lane_toml_arr_str(t, "modules", 0, "name", "?"), "bar") == 0);
    CHECK(strcmp(lane_toml_arr_str(t, "modules", 1, "name", "?"), "once") == 0);
    CHECK(lane_toml_arr_bool(t, "modules", 0, "respawn", 0) == 1);
    CHECK(lane_toml_arr_bool(t, "modules", 1, "respawn", 1) == 0);
    lane_toml_free(t);
}

static void test_conf_roundtrip(void)
{
    lane_conf cf;
    CHECK(lane_conf_load_text(&cf, CONF) == 0);
    CHECK(strcmp(lane_conf_str(&cf, "palette", "accent", "?"), "#ff9900") == 0);
    CHECK(lane_conf_module_count(&cf) == 2);
    CHECK(strcmp(lane_conf_module_name(&cf, 0), "bar") == 0);
    CHECK(lane_conf_module_respawn(&cf, 1) == 0);

    lane_strbuf out;
    CHECK(lane_sb_init(&out) == 0);
    CHECK(lane_conf_write_text(&cf, &out) == 0);
    const char *text = lane_sb_cstr(&out);

    lane_conf cf2;
    CHECK(lane_conf_load_text(&cf2, text) == 0);
    CHECK(strcmp(lane_conf_str(&cf2, "palette", "bg", "?"), "#0a0c10") == 0);
    CHECK(strcmp(lane_conf_str(&cf2, "palette", "font", "?"), "Noto Sans 11") == 0);
    CHECK(lane_conf_int(&cf2, "bar", "height", 0) == 30);
    CHECK(lane_conf_module_count(&cf2) == 2);
    CHECK(lane_conf_module_respawn(&cf2, 1) == 0);

    lane_conf_free(&cf);
    lane_conf_free(&cf2);
    lane_sb_free(&out);
}

static void contains(const char *hay, const char *needle, const char *what)
{
    if (!strstr(hay, needle)) {
        fprintf(stderr, "FALLA gen %s: no contiene \"%s\"\n", what, needle);
        n_fail++;
    }
}

static void test_generators(void)
{
    lane_conf cf;
    CHECK(lane_conf_load_text(&cf, CONF) == 0);

    lane_strbuf out;
    CHECK(lane_sb_init(&out) == 0);

    CHECK(lane_gen_tint2(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "panel_size = 100% 30", "tint2");
    contains(lane_sb_cstr(&out), "background_color = #0a0c10 97", "tint2");
    contains(lane_sb_cstr(&out), "border_color = #504945 100", "tint2");
    contains(lane_sb_cstr(&out), "battery_font_color = #83a598 100", "tint2");
    contains(lane_sb_cstr(&out), "Noto Sans 11", "tint2");
    lane_sb_reset(&out);

    CHECK(lane_gen_rofi(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "background-color: #0a0c10;", "rofi");
    contains(lane_sb_cstr(&out), "text-color: #ff9900;", "rofi");
    contains(lane_sb_cstr(&out), "width: 520px;", "rofi");
    contains(lane_sb_cstr(&out), "placeholder-color: #928374;", "rofi");
    lane_sb_reset(&out);

    CHECK(lane_gen_dunst(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "frame_color = \"#ff9900\"", "dunst");
    contains(lane_sb_cstr(&out), "timeout = 5000", "dunst");
    contains(lane_sb_cstr(&out), "corner_radius = 10", "dunst");
    contains(lane_sb_cstr(&out), "notification_limit = 4", "dunst");
    lane_sb_reset(&out);

    CHECK(lane_gen_xfe(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "[SETTINGS]", "xfe");
    contains(lane_sb_cstr(&out), "selbackcolor = #ff9900", "xfe");
    contains(lane_sb_cstr(&out), "font = Noto Sans,110,normal,regular", "xfe");
    contains(lane_sb_cstr(&out), "textfont = Noto Sans Mono,110,normal,regular", "xfe");
    lane_sb_free(&out);

    lane_conf_free(&cf);
}

static void test_visual_defaults(void)
{
    lane_conf cf;
    CHECK(lane_conf_load_text(&cf, "[palette]\n") == 0);
    lane_strbuf out;
    CHECK(lane_sb_init(&out) == 0);

    CHECK(lane_gen_tint2(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "panel_size = 700 44", "tint2 defaults");
    contains(lane_sb_cstr(&out), "rounded = 22", "tint2 defaults");
    contains(lane_sb_cstr(&out), "panel_position = bottom center horizontal", "tint2 defaults");
    lane_sb_reset(&out);

    CHECK(lane_gen_rofi(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "width: 640px;", "rofi defaults");
    contains(lane_sb_cstr(&out), "height: 460px;", "rofi defaults");
    contains(lane_sb_cstr(&out), "lines: 8;", "rofi defaults");
    lane_sb_reset(&out);

    CHECK(lane_gen_dunst(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "width = 340", "dunst defaults");
    contains(lane_sb_cstr(&out), "corner_radius = 10", "dunst defaults");
    contains(lane_sb_cstr(&out), "notification_limit = 4", "dunst defaults");
    lane_sb_reset(&out);

    CHECK(lane_gen_xfe(&cf, &out) == 0);
    contains(lane_sb_cstr(&out), "font = DejaVu Sans,110,normal,regular", "xfe defaults");

    lane_sb_free(&out);
    lane_conf_free(&cf);
}

int main(void)
{
    test_toml();
    test_arr();
    test_conf_roundtrip();
    test_generators();
    test_visual_defaults();

    if (n_fail) {
        fprintf(stderr, "test_conf: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_conf: TODO OK\n");
    return 0;
}
