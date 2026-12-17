#include "lane/edit.h"
#include "lane/log.h"

#include <stdio.h>
#include <string.h>

#define LANE_EDIT_FONT "DejaVu Sans Mono 11"
#define LANE_EDIT_STATUS_H 22

int lane_edit_open(lane_edit *e, const char *disp, const char *path,
                   int win_w, int win_h)
{
    memset(e, 0, sizeof *e);
    if (lane_xwin_open_geom(&e->xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0)
        return -1;
    lane_xwin_set_title(&e->xw, "lane-edit");
    lane_xwin_set_class(&e->xw, "lane-edit", "Lane-edit");
    if (lane_draw_init_xcb(&e->draw, &e->xw) != 0) {
        lane_xwin_close(&e->xw);
        return -1;
    }
    lane_textarea_init(&e->ta, LANE_EDIT_FONT,
                       lane_color_rgba(0.90, 0.90, 0.90, 1.0),
                       lane_color_rgba(0.055, 0.066, 0.090, 1.0));
    if (path && *path) {
        snprintf(e->path, sizeof e->path, "%s", path);
        if (lane_textarea_load(&e->ta, e->path) != 0)
            snprintf(e->status, sizeof e->status, "nuevo: %s", e->path);
        else
            snprintf(e->status, sizeof e->status, "%s", e->path);
    } else {
        snprintf(e->path, sizeof e->path, "sin-nombre.txt");
        snprintf(e->status, sizeof e->status, "nuevo buffer");
    }
    return 0;
}

void lane_edit_draw(lane_edit *e)
{
    int w = e->draw.w, h = e->draw.h;
    lane_draw_clear(&e->draw, lane_color_rgba(0.055, 0.066, 0.090, 1.0));
    lane_textarea_draw(&e->ta, &e->draw, 0, 0, (double)w,
                       (double)h - LANE_EDIT_STATUS_H);

    lane_color stbg = lane_color_rgba(0.13, 0.15, 0.19, 1.0);
    lane_draw_rect(&e->draw, 0, (double)h - LANE_EDIT_STATUS_H, (double)w,
                   LANE_EDIT_STATUS_H, stbg);
    char left[1200];
    snprintf(left, sizeof left, "%s %s", e->ta.modified ? "[+]" : "   ",
             e->status);
    lane_draw_text(&e->draw, 8, (double)h - LANE_EDIT_STATUS_H + 4,
                   "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0), left);
    lane_draw_text(&e->draw, (double)w - 150, (double)h - LANE_EDIT_STATUS_H + 4,
                   "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0),
                   "Ctrl+S guardar  Ctrl+Q salir");
    lane_draw_flush_xcb(&e->draw);
}

void lane_edit_key(lane_edit *e, unsigned keysym, const char *text, int ctrl)
{
    if (ctrl && (keysym == 's' || keysym == 'S')) {
        if (lane_textarea_save(&e->ta, e->path) == 0) {
            e->ta.modified = 0;
            snprintf(e->status, sizeof e->status, "guardado: %s", e->path);
        } else {
            snprintf(e->status, sizeof e->status, "FALLO guardando %s",
                     e->path);
        }
        return;
    }
    if (ctrl && (keysym == 'q' || keysym == 'Q'))
        return;

    if (keysym >= 0xff50 && keysym <= 0xffff && keysym != 0xff5b) {
        lane_textarea_key(&e->ta, keysym);
        return;
    }
    if (text && *text && (keysym < 0xff00 || keysym > 0xffff))
        lane_textarea_insert(&e->ta, text);
}

void lane_edit_close(lane_edit *e)
{
    lane_textarea_free(&e->ta);
    lane_draw_finish(&e->draw);
    lane_xwin_close(&e->xw);
}
