#include "lane/gen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned int r, g, b;
} gen_rgb;

typedef struct {
    const char *bg;
    const char *fg;
    const char *accent;
    const char *urgent;
    const char *font;
    const char *font_small;
    const char *font_mono;
    const char *bg_card;
    const char *bg_focus;
    const char *bg_sidebar;
    const char *fg_on_color;
    const char *muted;
    const char *separator;
    char bg_card_derived[8];
    char bg_focus_derived[8];
    char bg_sidebar_derived[8];
    char muted_derived[8];
    char separator_derived[8];
} gen_theme;

static int gen_hex_digit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int gen_parse_hex(const char *s, gen_rgb *rgb)
{
    if (!s || s[0] != '#' || strlen(s) != 7) return -1;
    unsigned int values[3];
    for (int i = 0; i < 3; i++) {
        int hi = gen_hex_digit(s[1 + i * 2]);
        int lo = gen_hex_digit(s[2 + i * 2]);
        if (hi < 0 || lo < 0) return -1;
        values[i] = (unsigned int)(hi * 16 + lo);
    }
    rgb->r = values[0];
    rgb->g = values[1];
    rgb->b = values[2];
    return 0;
}

static int gen_mix(const char *base, const char *overlay, int base_percent,
                   char out[8])
{
    gen_rgb a, b;
    if (gen_parse_hex(base, &a) != 0 || gen_parse_hex(overlay, &b) != 0)
        return -1;
    if (base_percent < 0) base_percent = 0;
    if (base_percent > 100) base_percent = 100;
    int overlay_percent = 100 - base_percent;
    unsigned int r = (a.r * (unsigned int)base_percent +
                      b.r * (unsigned int)overlay_percent + 50) / 100;
    unsigned int g = (a.g * (unsigned int)base_percent +
                      b.g * (unsigned int)overlay_percent + 50) / 100;
    unsigned int blue = (a.b * (unsigned int)base_percent +
                         b.b * (unsigned int)overlay_percent + 50) / 100;
    static const char digits[] = "0123456789abcdef";
    out[0] = '#';
    out[1] = digits[(r >> 4) & 0xf];
    out[2] = digits[r & 0xf];
    out[3] = digits[(g >> 4) & 0xf];
    out[4] = digits[g & 0xf];
    out[5] = digits[(blue >> 4) & 0xf];
    out[6] = digits[blue & 0xf];
    out[7] = '\0';
    return 0;
}

static const char *gen_palette_str(const lane_conf *cf, const char *key)
{
    const char *value = lane_conf_str(cf, "palette", key, NULL);
    return value && *value ? value : NULL;
}

static void gen_color(const char *explicit_value, const char *fallback,
                      const char *base, const char *overlay, int base_percent,
                      char derived[8], const char **destination)
{
    if (explicit_value) {
        *destination = explicit_value;
        return;
    }
    if (gen_mix(base, overlay, base_percent, derived) == 0) {
        *destination = derived;
        return;
    }
    *destination = fallback;
}

static void gen_theme_init(gen_theme *t, const lane_conf *cf)
{
    memset(t, 0, sizeof *t);
    t->bg = gen_palette_str(cf, "bg");
    if (!t->bg) t->bg = "#1d2021";
    t->fg = gen_palette_str(cf, "fg");
    if (!t->fg) t->fg = "#ebdbb2";
    t->accent = gen_palette_str(cf, "accent");
    if (!t->accent) t->accent = "#d79921";
    t->font = gen_palette_str(cf, "font");
    if (!t->font) t->font = "DejaVu Sans 11";
    t->font_small = gen_palette_str(cf, "font_small");
    if (!t->font_small) t->font_small = "DejaVu Sans 9";
    t->font_mono = gen_palette_str(cf, "font_mono");
    if (!t->font_mono) t->font_mono = "DejaVu Sans Mono 11";

    const char *card = gen_palette_str(cf, "bg_card");
    const char *focus = gen_palette_str(cf, "bg_focus");
    gen_color(focus, "#3c3836", t->bg, t->fg, 84,
              t->bg_focus_derived, &t->bg_focus);
    gen_color(card, focus ? focus : "#282828", t->bg, t->fg, 92,
              t->bg_card_derived, &t->bg_card);
    gen_color(gen_palette_str(cf, "bg_sidebar"), "#141516",
              t->bg, "#000000", 55, t->bg_sidebar_derived, &t->bg_sidebar);
    gen_color(gen_palette_str(cf, "muted"), "#928374",
              t->bg, t->fg, 45, t->muted_derived, &t->muted);
    gen_color(gen_palette_str(cf, "separator"), "#504945",
              t->bg, t->fg, 75, t->separator_derived, &t->separator);

    t->fg_on_color = gen_palette_str(cf, "fg_on_color");
    if (!t->fg_on_color) t->fg_on_color = t->bg;
    t->urgent = gen_palette_str(cf, "urgent");
    if (!t->urgent) t->urgent = "#cc241d";
}

static void gen_xfe_font(const char *font, char *out, size_t cap)
{
    if (strchr(font, ',')) {
        snprintf(out, cap, "%s", font);
        return;
    }
    const char *last = strrchr(font, ' ');
    if (last && last != font && last[1]) {
        char *end = NULL;
        long size = strtol(last + 1, &end, 10);
        if (end && end != last + 1 && *end == '\0' && size > 0 && size <= 1000) {
            int family_len = (int)(last - font);
            snprintf(out, cap, "%.*s,%ld,normal,regular",
                     family_len, font, size * 10);
            return;
        }
    }
    snprintf(out, cap, "%s,100,normal,regular", font);
}

static const char *gen_panel_position(const char *position)
{
    if (!strcmp(position, "top")) return "top center horizontal";
    if (!strcmp(position, "left")) return "center left vertical";
    if (!strcmp(position, "right")) return "center right vertical";
    return "bottom center horizontal";
}

#define GEN_ADD(...) do { if (lane_sb_addf(out, __VA_ARGS__) != 0) return -1; } while (0)

int lane_gen_tint2(const lane_conf *cf, lane_strbuf *out)
{
    gen_theme t;
    gen_theme_init(&t, cf);
    const char *position = lane_conf_str(cf, "bar", "position", "bottom");
    long height = lane_conf_int(cf, "bar", "height", 44);
    if (height < 1) height = 44;
    long width_percent = lane_conf_int(cf, "bar", "width", 0);
    if (width_percent > 100) width_percent = 100;
    long width_px = lane_conf_int(cf, "bar", "width_px", -1);
    if (width_px < 0) width_px = width_percent > 0 ? 0 : 700;
    long margin = lane_conf_int(cf, "bar", "margin", 12);
    if (margin < 0) margin = 0;
    long gap = lane_conf_int(cf, "bar", "gap", 16);
    if (gap < 0) gap = 0;
    long radius = lane_conf_int(cf, "bar", "radius", height / 2);
    if (radius < 0) radius = height / 2;
    const char *battery = lane_conf_str(cf, "telemetry", "battery", t.accent);

    GEN_ADD("# Generado por lane-integrador desde la config Lane. NO editar a mano.\n");
    GEN_ADD("rounded = %ld\n", radius);
    GEN_ADD("border_width = 1\n");
    GEN_ADD("border_sides = LRTB\n");
    GEN_ADD("background_color = %s 97\n", t.bg_card);
    GEN_ADD("border_color = %s 100\n", t.separator);
    GEN_ADD("background_color_hover = %s 100\n", t.bg_focus);
    GEN_ADD("border_color_hover = %s 100\n", t.accent);
    GEN_ADD("\nrounded = 6\n");
    GEN_ADD("border_width = 1\n");
    GEN_ADD("background_color = %s 100\n", t.bg_focus);
    GEN_ADD("border_color = %s 100\n", t.accent);
    GEN_ADD("\nrounded = 6\n");
    GEN_ADD("border_width = 1\n");
    GEN_ADD("background_color = %s 100\n", t.bg_card);
    GEN_ADD("border_color = %s 100\n", t.urgent);

    GEN_ADD("\npanel_monitor = primary\n");
    GEN_ADD("panel_position = %s\n", gen_panel_position(position));
    if (width_px > 0)
        GEN_ADD("panel_size = %ld %ld\n", width_px, height);
    else
        GEN_ADD("panel_size = %ld%% %ld\n",
                width_percent > 0 ? width_percent : 100, height);
    if (!strcmp(position, "left") || !strcmp(position, "right"))
        GEN_ADD("panel_margin = %ld 0\n", margin);
    else
        GEN_ADD("panel_margin = 0 %ld\n", margin);
    GEN_ADD("panel_padding = 12 8 %ld\n", gap);
    GEN_ADD("panel_dock = 0\n");
    GEN_ADD("panel_layer = top\n");
    GEN_ADD("strut_policy = none\n");
    GEN_ADD("panel_background_id = 1\n");
    GEN_ADD("panel_items = LTSBC\n");

    GEN_ADD("\ntaskbar_mode = single_desktop\n");
    GEN_ADD("taskbar_background_id = 0\n");
    GEN_ADD("taskbar_name = 0\n");
    GEN_ADD("taskbar_padding = 4 4 8\n");
    GEN_ADD("task_padding = 6 4\n");
    GEN_ADD("task_font = %s\n", t.font);
    GEN_ADD("task_font_color = %s 100\n", t.fg);
    GEN_ADD("task_active_font_color = %s 100\n", t.accent);
    GEN_ADD("task_urgent_font_color = %s 100\n", t.urgent);
    GEN_ADD("task_background_id = 0\n");
    GEN_ADD("task_active_background_id = 2\n");
    GEN_ADD("task_urgent_background_id = 3\n");

    GEN_ADD("\nlauncher_icon_theme = Lane\n");
    GEN_ADD("launcher_padding = 4 4 8\n");
    GEN_ADD("launcher_background_id = 0\n");
    GEN_ADD("launcher_icon_background_id = 0\n");
    GEN_ADD("launcher_icon_size = 24\n");

    GEN_ADD("\nsystray_padding = 4 4 8\n");
    GEN_ADD("systray_background_id = 0\n");
    GEN_ADD("systray_sort = right2left\n");
    GEN_ADD("systray_icon_size = 20\n");

    GEN_ADD("\ntime1_format = %%H:%%M\n");
    GEN_ADD("time1_font = %s\n", t.font);
    GEN_ADD("clock_font_color = %s 100\n", t.fg);
    GEN_ADD("clock_padding = 8 4\n");
    GEN_ADD("clock_background_id = 0\n");
    GEN_ADD("clock_tooltip = %%A %%d de %%B\n");

    GEN_ADD("\nbat1_font = %s\n", t.font);
    GEN_ADD("bat2_font = %s\n", t.font);
    GEN_ADD("battery_font_color = %s 100\n", battery);
    GEN_ADD("bat1_format = %%p\n");
    GEN_ADD("bat2_format = %%t\n");
    GEN_ADD("battery_padding = 4 4\n");
    GEN_ADD("battery_background_id = 0\n");
    return 0;
}

int lane_gen_rofi(const lane_conf *cf, lane_strbuf *out)
{
    gen_theme t;
    gen_theme_init(&t, cf);
    long width = lane_conf_int(cf, "launcher", "width",
                               lane_conf_int(cf, "launcher", "size", 640));
    long height = lane_conf_int(cf, "launcher", "height", 460);
    long rows = lane_conf_int(cf, "launcher", "rows", 8);
    long columns = lane_conf_int(cf, "launcher", "columns", 1);
    long radius = lane_conf_int(cf, "launcher", "radius", 6);
    long input_radius = lane_conf_int(cf, "launcher", "input_radius", 22);
    if (width < 1) width = 640;
    if (height < 1) height = 460;
    if (rows < 1) rows = 8;
    if (columns < 1) columns = 1;
    if (radius < 0) radius = 6;
    if (input_radius < 0) input_radius = 22;
    const char *font_large = gen_palette_str(cf, "font_large");
    if (!font_large) font_large = "DejaVu Sans 14";

    GEN_ADD("/**********\n");
    GEN_ADD(" * Generado por lane-integrador desde la config Lane. NO editar a mano.\n");
    GEN_ADD(" * fondo=%s tarjeta=%s foco=%s acento=%s fuente=%s\n",
            t.bg, t.bg_card, t.bg_focus, t.accent, t.font);
    GEN_ADD(" **********/\n");
    GEN_ADD("configuration {\n");
    GEN_ADD("    modes: [ drun ];\n");
    GEN_ADD("    drun-display-format: \"{name}\";\n");
    GEN_ADD("}\n\n");
    GEN_ADD("* {\n");
    GEN_ADD("    background-color: %s;\n", t.bg);
    GEN_ADD("    text-color: %s;\n", t.fg);
    GEN_ADD("    border-color: %s;\n", t.separator);
    GEN_ADD("    font: \"%s\";\n", t.font);
    GEN_ADD("}\n\n");
    GEN_ADD("window {\n");
    GEN_ADD("    width: %ldpx;\n", width);
    GEN_ADD("    height: %ldpx;\n", height);
    GEN_ADD("    background-color: %s;\n", t.bg);
    GEN_ADD("    border: 1px;\n");
    GEN_ADD("    border-color: %s;\n", t.separator);
    GEN_ADD("    border-radius: %ldpx;\n", radius);
    GEN_ADD("    padding: 2px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("mainbox {\n");
    GEN_ADD("    background-color: %s;\n", t.bg_card);
    GEN_ADD("    border-radius: 4px;\n");
    GEN_ADD("    padding: 8px;\n");
    GEN_ADD("    spacing: 8px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("inputbar {\n");
    GEN_ADD("    background-color: %s;\n", t.bg_focus);
    GEN_ADD("    border: 0;\n");
    GEN_ADD("    border-radius: %ldpx;\n", input_radius);
    GEN_ADD("    padding: 10px 16px;\n");
    GEN_ADD("    spacing: 8px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("entry {\n");
    GEN_ADD("    font: \"%s\";\n", font_large);
    GEN_ADD("    placeholder: \"Buscar aplicaciones...\";\n");
    GEN_ADD("    placeholder-color: %s;\n", t.muted);
    GEN_ADD("    text-color: %s;\n", t.fg);
    GEN_ADD("    cursor-color: %s;\n", t.accent);
    GEN_ADD("    cursor-width: 2px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("listview {\n");
    GEN_ADD("    lines: %ld;\n", rows);
    GEN_ADD("    columns: %ld;\n", columns);
    GEN_ADD("    spacing: 4px;\n");
    GEN_ADD("    scrollbar: true;\n");
    GEN_ADD("    scrollbar-width: 4px;\n");
    GEN_ADD("    cycle: true;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("element {\n");
    GEN_ADD("    background-color: %s;\n", t.bg_card);
    GEN_ADD("    text-color: %s;\n", t.fg);
    GEN_ADD("    padding: 8px 12px;\n");
    GEN_ADD("    margin: 2px 0px;\n");
    GEN_ADD("    border-radius: 6px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("element selected {\n");
    GEN_ADD("    background-color: %s;\n", t.bg_focus);
    GEN_ADD("    text-color: %s;\n", t.accent);
    GEN_ADD("    border: 1px;\n");
    GEN_ADD("    border-color: %s;\n", t.accent);
    GEN_ADD("}\n\n");
    GEN_ADD("element-text {\n");
    GEN_ADD("    text-color: inherit;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("element-icon {\n");
    GEN_ADD("    size: 32px;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("scrollbar {\n");
    GEN_ADD("    width: 4px;\n");
    GEN_ADD("    handle-width: 4px;\n");
    GEN_ADD("    handle-color: %s;\n", t.accent);
    GEN_ADD("    background-color: %s;\n", t.separator);
    GEN_ADD("    handle-rounded-corners: true;\n");
    GEN_ADD("}\n\n");
    GEN_ADD("num-filtered-rows, num-rows {\n");
    GEN_ADD("    text-color: %s;\n", t.muted);
    GEN_ADD("    font: \"%s\";\n", t.font_small);
    GEN_ADD("}\n");
    return 0;
}

int lane_gen_dunst(const lane_conf *cf, lane_strbuf *out)
{
    gen_theme t;
    gen_theme_init(&t, cf);
    long timeout = lane_conf_int(cf, "notify", "timeout",
                                 lane_conf_int(cf, "notify", "timeout_ms", 5000));
    long width = lane_conf_int(cf, "notify", "width", 340);
    long margin = lane_conf_int(cf, "notify", "margin", 12);
    long gap = lane_conf_int(cf, "notify", "gap", 8);
    long radius = lane_conf_int(cf, "notify", "radius", 10);
    long padding = lane_conf_int(cf, "notify", "padding", 12);
    long icon_size = lane_conf_int(cf, "notify", "icon_size", 24);
    long max_visible = lane_conf_int(cf, "notify", "max_visible", 4);
    if (width < 1) width = 340;
    if (margin < 0) margin = 0;
    if (gap < 0) gap = 0;
    if (radius < 0) radius = 10;
    if (padding < 0) padding = 12;
    if (icon_size < 1) icon_size = 24;
    if (max_visible < 1) max_visible = 4;

    GEN_ADD("# Generado por lane-integrador desde la config Lane. NO editar a mano.\n");
    GEN_ADD("[global]\n");
    GEN_ADD("    font = %s\n", t.font);
    GEN_ADD("    background = \"%s\"\n", t.bg_card);
    GEN_ADD("    foreground = \"%s\"\n", t.fg);
    GEN_ADD("    highlight = \"%s\"\n", t.accent);
    GEN_ADD("    frame_color = \"%s\"\n", t.accent);
    GEN_ADD("    frame_width = 3\n");
    GEN_ADD("    corner_radius = %ld\n", radius);
    GEN_ADD("    timeout = %ld\n", timeout);
    GEN_ADD("    origin = top-right\n");
    GEN_ADD("    offset = (%ld, %ld)\n", margin, margin);
    GEN_ADD("    width = %ld\n", width);
    GEN_ADD("    gap_size = %ld\n", gap);
    GEN_ADD("    notification_limit = %ld\n", max_visible);
    GEN_ADD("    icon_position = left\n");
    GEN_ADD("    max_icon_size = %ld\n", icon_size);
    GEN_ADD("    markup = full\n");
    GEN_ADD("    sort = yes\n");
    GEN_ADD("    indicate_hidden = yes\n");
    GEN_ADD("    layer = top\n");
    GEN_ADD("    separator_color = \"%s\"\n", t.separator);
    GEN_ADD("    separator_height = 1\n");
    GEN_ADD("    padding = %ld\n", padding);
    GEN_ADD("    alignment = left\n");
    GEN_ADD("    vertical_alignment = top\n");
    GEN_ADD("    word_wrap = yes\n");
    GEN_ADD("    ellipsize = end\n");
    GEN_ADD("    format = \"<b>%%s</b>\\n%%b\"\n");

    GEN_ADD("\n[urgency_low]\n");
    GEN_ADD("    background = \"%s\"\n", t.bg_card);
    GEN_ADD("    foreground = \"%s\"\n", t.muted);
    GEN_ADD("    frame_color = \"%s\"\n", t.separator);
    GEN_ADD("\n[urgency_normal]\n");
    GEN_ADD("    background = \"%s\"\n", t.bg_card);
    GEN_ADD("    foreground = \"%s\"\n", t.fg);
    GEN_ADD("    frame_color = \"%s\"\n", t.accent);
    GEN_ADD("\n[urgency_critical]\n");
    GEN_ADD("    background = \"%s\"\n", t.bg_card);
    GEN_ADD("    foreground = \"%s\"\n", t.fg);
    GEN_ADD("    frame_color = \"%s\"\n", t.urgent);
    GEN_ADD("    timeout = 0\n");
    return 0;
}

int lane_gen_xfe(const lane_conf *cf, lane_strbuf *out)
{
    gen_theme t;
    gen_theme_init(&t, cf);
    char font[512];
    char mono[512];
    gen_xfe_font(t.font, font, sizeof font);
    gen_xfe_font(t.font_mono, mono, sizeof mono);

    GEN_ADD("# Generado por lane-integrador desde la config Lane. NO editar a mano.\n");
    GEN_ADD("[SETTINGS]\n");
    GEN_ADD("font = %s\n", font);
    GEN_ADD("textfont = %s\n", mono);
    GEN_ADD("basecolor = %s\n", t.bg_card);
    GEN_ADD("bordercolor = %s\n", t.separator);
    GEN_ADD("backcolor = %s\n", t.bg);
    GEN_ADD("forecolor = %s\n", t.fg);
    GEN_ADD("selbackcolor = %s\n", t.accent);
    GEN_ADD("selforecolor = %s\n", t.fg_on_color);
    GEN_ADD("listbackcolor = %s\n", t.bg_card);
    GEN_ADD("listforecolor = %s\n", t.fg);
    GEN_ADD("highlightcolor = %s\n", t.bg_focus);
    GEN_ADD("pbarcolor = %s\n", t.accent);
    GEN_ADD("attentioncolor = %s\n", t.urgent);
    GEN_ADD("scrollbarcolor = %s\n", t.bg_focus);
    GEN_ADD("hilitecolor = %s\n", t.bg_focus);
    GEN_ADD("shadowcolor = %s\n", t.separator);
    return 0;
}

#undef GEN_ADD
