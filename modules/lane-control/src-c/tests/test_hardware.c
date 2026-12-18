/* test_hardware — B8/B9: parseo setxkbmap/xrandr y construcción de
 * comandos, sin X para las partes puras; consulta real si hay display.
 */

#include "lane/hardware.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FALLA: %s\n", msg); fails++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

static const char *QUERY =
    "setxkbmap -query\n"
    "rules:      evdev\n"
    "model:      pc105\n"
    "layout:     us,es\n"
    "variant:    ,\n"
    "options:    grp:alt_shift_toggle\n";

static const char *XRANDR =
    "Screen 0: minimum 320 x 200, current 1920 x 1080, maximum 16384 x 16384\n"
    "DP-1 connected primary 1920x1080+0+0 (normal left inverted right) 509mm x 286mm\n"
    "   1920x1080     60.00*+  59.94    50.00    30.00\n"
    "   1680x1050     59.88\n"
    "   1280x720      60.00    59.94\n"
    "HDMI-1 disconnected (normal left inverted right)\n"
    "   1920x1080i    60.00\n";

int main(void)
{
    lane_kbd_state k;

    /* ---------- teclado: parseo puro ---------- */
    CHECK(lane_kbd_parse_query(QUERY, &k) == 0, "parse -query");
    CHECK(k.n == 2, "dos layouts");
    CHECK(!strcmp(k.layouts[0], "us") && !strcmp(k.layouts[1], "es"),
          "layouts us,es");
    CHECK(!strcmp(k.model, "pc105"), "model");
    CHECK(!strcmp(k.options, "grp:alt_shift_toggle"), "options");
    CHECK(k.current == 0, "current inicial");

    char cmd[256];
    CHECK(lane_kbd_switch_cmd(&k, 1, cmd, sizeof cmd) == 0,
          "switch_cmd ok");
    CHECK(!strcmp(cmd, "setxkbmap -layout es -variant ,"),
          "cmd con variant");
    CHECK(lane_kbd_switch_cmd(&k, -1, cmd, sizeof cmd) != 0,
          "idx invalido rechazado");
    CHECK(lane_kbd_index_of(&k, "es") == 1, "index_of es");
    CHECK(lane_kbd_index_of(&k, "de") == -1, "index_of ausente");

    lane_kbd_state k2;
    const char *minq = "layout:     es\n";
    CHECK(lane_kbd_parse_query(minq, &k2) == 0, "query minima");
    CHECK(k2.n == 1 && !strcmp(k2.layouts[0], "es"), "un layout");
    CHECK(lane_kbd_switch_cmd(&k2, 0, cmd, sizeof cmd) == 0 &&
              !strcmp(cmd, "setxkbmap -layout es"),
          "cmd sin variant");

    /* ---------- pantallas: parseo puro ---------- */
    lane_screen_mode modes[LANE_MODES_MAX];
    int nm = lane_screens_modes_parse(XRANDR, "DP-1", modes,
                                      LANE_MODES_MAX);
    CHECK(nm == 3, "3 modos de DP-1 (ignora HDMI desconectado)");
    CHECK(modes[0].w == 1920 && modes[0].h == 1080, "modo 0 1920x1080");
    CHECK(modes[0].current && modes[0].preferred, "modo 0 *+");
    CHECK(!strcmp(modes[0].rate, "60.00"), "rate limpio");
    CHECK(!modes[1].current && !modes[1].preferred, "modo 1 sin marcas");
    CHECK(modes[2].w == 1280 && modes[2].h == 720, "modo 2 1280x720");

    CHECK(lane_screens_modes_parse(XRANDR, "HDMI-1", modes,
                                   LANE_MODES_MAX) == 0,
          "HDMI desconectado sin modos");
    CHECK(lane_screens_modes_parse(XRANDR, "VGA-1", modes,
                                   LANE_MODES_MAX) == 0,
          "output inexistente sin modos");

    /* ---------- construcción de comandos ---------- */
    CHECK(lane_xrandr_mode_cmd("DP-1", 1280, 720, cmd, sizeof cmd) == 0 &&
              !strcmp(cmd, "xrandr --output DP-1 --mode 1280x720"),
          "mode_cmd");
    CHECK(lane_xrandr_rotate_cmd("DP-1", "left", cmd, sizeof cmd) == 0 &&
              !strcmp(cmd, "xrandr --output DP-1 --rotate left"),
          "rotate_cmd");
    CHECK(lane_xrandr_rotate_cmd("DP-1", "malvolteado", cmd,
                                 sizeof cmd) != 0,
          "rotación inválida rechazada");
    char pair[256];
    CHECK(lane_xrandr_pair_cmd("DP-1", 0, 0, 1920, "HDMI-1", pair,
                               sizeof pair) == 0 &&
              strstr(pair, "xrandr --output DP-1 --pos 0x0") &&
              strstr(pair, "--output HDMI-1 --pos 1920x0 --auto"),
          "pair_cmd");

    /* apply fail-soft sin display/binario */
    CHECK(lane_xrandr_apply("xrandr --output DP-1 --mode 1920x1080") != 0 ||
              getenv("DISPLAY"),
          "xrandr apply fail-soft");
    CHECK(lane_xrandr_apply("rm -rf /") != 0, "comando no xrandr");
    CHECK(lane_kbd_query(&k) != 0 || k.n > 0,
          "kbd query real o fail-soft");

    if (fails) { printf("%d fallos\n", fails); return 1; }
    printf("TODO OK\n");
    return 0;
}
