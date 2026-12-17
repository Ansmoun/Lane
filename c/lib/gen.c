#include "lane/gen.h"

#include <stdio.h>

int lane_gen_tint2(const lane_conf *cf, lane_strbuf *out)
{
    const char *bg = lane_conf_str(cf, "palette", "bg", "#12151a");
    const char *fg = lane_conf_str(cf, "palette", "fg", "#e6e6e6");
    const char *accent = lane_conf_str(cf, "palette", "accent", "#5a9bd8");
    const char *font = lane_conf_str(cf, "palette", "font", "DejaVu Sans 10");
    const char *scale = lane_conf_str(cf, "bar", "theme", "lane");
    long width = lane_conf_int(cf, "bar", "width", 0);
    long height = lane_conf_int(cf, "bar", "height", 28);
    (void)scale;

    if (lane_sb_addf(out,
"# Generado por lane-integrador desde la config Lane. NO editar a mano.\n"
"# Fuentes: fondo=%s fg=%s accent=%s fuente=%s\n"
"panel_items = LTSC\n"
"\n"
"panel_size = %ld%% %ld\n"
"panel_margin = 0 0 0\n"
"panel_padding = 4 4\n"
"panel_dock = 0\n"
"panel_layer = top\n"
"panel_wm_strut_policy = follow_size\n"
"panel_background_id = 1\n"
"\n"
"taskbar_mode = single_desktop\n"
"taskbar_background_id = 2\n"
"taskbar_name = 0\n"
"\n"
"task_padding = 4 2\n"
"task_font = %s\n"
"task_font_color = %s 100\n"
"task_active_font_color = %s 100\n"
"task_background_id = 0\n"
"task_active_background_id = 3\n"
"\n"
"launcher_icon_theme = Lane\n"
"launcher_padding = 2 2\n"
"launcher_background_id = 0\n"
"\n"
"systray_padding = 4 2 4\n"
"systray_background_id = 2\n"
"systray_sort = right2left\n"
"systray_icon_size = 18\n"
"\n"
"time1_format = %%H:%%M\n"
"time1_font = %s\n"
"clock_padding = 4 2\n"
"clock_background_id = 2\n"
"clock_tooltip = %%A %%d de %%B\n"
"\n"
"rounded = 0\n"
"border_width = 0\n"
"background_color = %s 100\n"
"border_color = %s 100\n"
"\n"
"rounded = 0\n"
"border_width = 0\n"
"background_color = %s 100\n"
"border_color = %s 100\n"
"\n"
"rounded = 2\n"
"border_width = 1\n"
"background_color = %s 40\n"
"border_color = %s 100\n",
bg, fg, accent, font,
width ? width : 100, height,
font, fg, accent,
font, bg, accent, bg, bg, bg, accent))
        return -1;
    return 0;
}

int lane_gen_rofi(const lane_conf *cf, lane_strbuf *out)
{
    const char *bg = lane_conf_str(cf, "palette", "bg", "#12151a");
    const char *fg = lane_conf_str(cf, "palette", "fg", "#e6e6e6");
    const char *accent = lane_conf_str(cf, "palette", "accent", "#5a9bd8");
    const char *font = lane_conf_str(cf, "palette", "font", "DejaVu Sans 10");
    long w = lane_conf_int(cf, "launcher", "size", 480);
    long h = lane_conf_int(cf, "launcher", "rows", 12);

    if (lane_sb_addf(out,
"/**********\n"
" * Generado por lane-integrador desde la config Lane. NO editar a mano.\n"
" * fondo=%s fg=%s accent=%s fuente=%s\n"
" **********/\n"
"* {\n"
"    background:     %s;\n"
"    background-color: %s;\n"
"    foreground:     %s;\n"
"    accent:         %s;\n"
"    font:           \"%s\";\n"
"}\n"
"\n"
"window {\n"
"    width:          %ldpx;\n"
"    height:         %ldem;\n"
"    background-color: %s;\n"
"    border:         1px;\n"
"    border-color:   %s;\n"
"}\n"
"\n"
"element selected {\n"
"    background-color: %s;\n"
"    text-color:     %s;\n"
"}\n"
"\n"
"inputbar {\n"
"    background-color: %s;\n"
"    text-color:     %s;\n"
"}\n",
bg, fg, accent, font,
bg, bg, fg, accent, font,
w, h / 10, bg, accent,
accent, bg,
bg, fg))
        return -1;
    return 0;
}

int lane_gen_dunst(const lane_conf *cf, lane_strbuf *out)
{
    const char *bg = lane_conf_str(cf, "palette", "bg", "#12151a");
    const char *fg = lane_conf_str(cf, "palette", "fg", "#e6e6e6");
    const char *accent = lane_conf_str(cf, "palette", "accent", "#5a9bd8");
    const char *font = lane_conf_str(cf, "palette", "font", "DejaVu Sans 10");
    long timeout = lane_conf_int(cf, "notify", "timeout_ms", 5000);

    if (lane_sb_addf(out,
"# Generado por lane-integrador desde la config Lane. NO editar a mano.\n"
"[global]\n"
"    font = %s\n"
"    background = \"%s\"\n"
"    foreground = \"%s\"\n"
"    frame_color = \"%s\"\n"
"    frame_width = 1\n"
"    timeout = %ld\n"
"    origin = top-right\n"
"    offset = 12x12\n"
"    gap_size = 4\n"
"    icon_position = left\n"
"    max_icon_size = 32\n"
"    markup = full\n"
"    sort = yes\n"
"    indicate_hidden = yes\n"
"    layer = top\n"
"\n"
"[urgency_low]\n"
"    background = \"%s\"\n"
"    foreground = \"%s\"\n"
"\n"
"[urgency_normal]\n"
"    background = \"%s\"\n"
"    foreground = \"%s\"\n"
"    frame_color = \"%s\"\n"
"\n"
"[urgency_critical]\n"
"    background = \"%s\"\n"
"    foreground = \"%s\"\n"
"    frame_color = \"%s\"\n"
"    timeout = 0\n",
font, bg, fg, accent, timeout,
bg, fg,
bg, fg, accent,
accent, bg, accent))
        return -1;
    return 0;
}

int lane_gen_xfe(const lane_conf *cf, lane_strbuf *out)
{
    const char *bg = lane_conf_str(cf, "palette", "bg", "#12151a");
    const char *fg = lane_conf_str(cf, "palette", "fg", "#e6e6e6");
    const char *accent = lane_conf_str(cf, "palette", "accent", "#5a9bd8");
    const char *font = lane_conf_str(cf, "palette", "font", "DejaVu Sans 10");

    if (lane_sb_addf(out,
"# Generado por lane-integrador desde la config Lane. NO editar a mano.\n"
"[Fonts]\n"
"font = %s\n"
"\n"
"[Colors]\n"
"background = %s\n"
"foreground = %s\n"
"selbackground = %s\n"
"selforeground = %s\n",
font, bg, fg, accent, bg))
        return -1;
    return 0;
}
