#include "lane/control.h"

#include <stdio.h>
#include <string.h>

static const char *CONF =
    "[palette]\n"
    "bg = \"#101216\"\n"
    "fg = \"#dddddd\"\n"
    "font = \"DejaVu Sans 11\"\n"
    "\n"
    "[[modules]]\n"
    "name = \"bar\"\n"
    "cmd = \"/opt/lane-bar/bin/lane-bar\"\n"
    "respawn = true\n";

static int fails;
static int wm_index(const lane_control *c)
{
    for (int i = 0; i < lane_conf_module_count(&((lane_control *)c)->cf); i++) {
        const char *n = lane_conf_module_name(&((lane_control *)c)->cf, i);
        if (n && !strcmp(n, "wm")) return i;
    }
    return -1;
}
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    const char *path = "/tmp/lane_control_conf.toml";
    FILE *f = fopen(path, "w");
    if (!f) { printf("FALLA: crear conf\n"); return 1; }
    fputs(CONF, f);
    fclose(f);

    lane_control c;
    CHECK(lane_control_open(&c, path, "/tmp") == 0, "open");
    CHECK(c.pal_idx == 1, "paleta inicial detectada (bosque)");
    CHECK(c.font_idx == 1, "fuente inicial detectada");
    CHECK(c.wm_idx == 0, "sin modulo wm al inicio");

    lane_control_cycle_wm(&c, 1);
    CHECK(c.wm_idx == 1, "cycle_wm -> icewm");
    lane_control_cycle_palette(&c, 1);
    lane_control_cycle_font(&c, 1);
    CHECK(c.pal_idx == 2, "cycle_palette -> tokyo");
    CHECK(c.font_idx == 2, "cycle_font");

    CHECK(lane_control_save(&c) == 0, "save aplica el wm elegido");
    CHECK(wm_index(&c) >= 0, "modulo wm presente tras save");
    CHECK(lane_conf_module_count(&c.cf) == 2, "modulo wm agregado (bar + wm)");

    lane_control c2;
    CHECK(lane_control_open(&c2, path, "/tmp") == 0, "releer conf guardada");
    CHECK(c2.pal_idx == 2, "paleta persistida");
    CHECK(c2.font_idx == 2, "fuente persistida");
    CHECK(c2.wm_idx == 1, "wm persistido");
    CHECK(lane_conf_module_count(&c2.cf) == 2, "bar sigue presente");
    int wi = wm_index(&c2);
    CHECK(wi >= 0 && !strcmp(lane_conf_module_cmd(&c2.cf, wi), "icewm"),
          "cmd del wm = icewm");

    lane_control_cycle_wm(&c2, 1);
    CHECK(c2.wm_idx == 2, "icewm -> bspwm");
    lane_control_cycle_wm(&c2, 3);
    CHECK(c2.wm_idx == 1, "wrap hacia atras vuelve a icewm");
    lane_control_cycle_wm(&c2, -1);
    CHECK(c2.wm_idx == 0, "wrap a ninguno");
    CHECK(lane_control_save(&c2) == 0, "save con ninguno");
    int wj = wm_index(&c2);
    CHECK(wj >= 0 && lane_conf_module_cmd(&c2.cf, wj)[0] == '\0',
          "ninguno deja cmd vacio");

    lane_control_close(&c);
    lane_control_close(&c2);
    CHECK(1, "close");

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
