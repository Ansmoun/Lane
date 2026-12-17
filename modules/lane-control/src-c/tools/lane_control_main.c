#include "lane/control.h"
#include "lane/draw.h"
#include "lane/log.h"
#include "lane/xwin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

#define ROWS 5
#define ROW_H 44
#define STATUS_H 24

typedef struct {
    lane_control ctl;
    lane_xwin xw;
    lane_draw draw;
    int sel;
    char status[256];
    int quads[ROWS][4];
} lane_ctl_ui;

static lane_color ctl_bg(void)   { return lane_color_rgba(0.055, 0.066, 0.090, 1.0); }
static lane_color ctl_row(void)  { return lane_color_rgba(0.13, 0.15, 0.19, 1.0); }
static lane_color ctl_sel(void)  { return lane_color_rgba(0.42, 0.62, 0.86, 1.0); }
static lane_color ctl_fg(void)   { return lane_color_rgba(0.90, 0.90, 0.90, 1.0); }
#define FONT "DejaVu Sans 11"

static void ui_sync(lane_ctl_ui *u)
{
    snprintf(u->status, sizeof u->status, "%s",
             LANE_PALETTES[u->ctl.pal_idx].name);
}

static void ui_draw(lane_ctl_ui *u)
{
    int w = u->draw.w, h = u->draw.h;
    lane_draw_clear(&u->draw, ctl_bg());

    double tw = 0;
    lane_draw_text_extent(&u->draw, "DejaVu Sans 16", "lane-control", &tw, NULL);
    lane_draw_text(&u->draw, (w - tw) / 2, 14, "DejaVu Sans 16",
                   ctl_sel(), "lane-control");

    const char *labels[ROWS];
    char wm[64], pal[64];
    snprintf(wm, sizeof wm, "%s", LANE_WMS[u->ctl.wm_idx]);
    snprintf(pal, sizeof pal, "%s", LANE_PALETTES[u->ctl.pal_idx].name);
    labels[0] = pal;
    labels[1] = LANE_FONTS[u->ctl.font_idx];
    labels[2] = wm;
    labels[3] = "aplicar y recargar";
    labels[4] = "salir";

    int y = 56;
    for (int i = 0; i < ROWS; i++) {
        u->quads[i][0] = 24;
        u->quads[i][1] = y;
        u->quads[i][2] = w - 48;
        u->quads[i][3] = ROW_H;
        lane_draw_rect(&u->draw, 24, y, (double)w - 48, ROW_H,
                       i == u->sel ? ctl_row() : lane_color_rgba(0.10, 0.12, 0.16, 1.0));
        lane_draw_rect_outline(&u->draw, 24, y, (double)w - 48, ROW_H,
                               i == u->sel ? ctl_sel()
                                           : lane_color_rgba(0.25, 0.28, 0.34, 1.0),
                               i == u->sel ? 2.0 : 1.0);
        const char *title = i == 0 ? "paleta" : i == 1 ? "fuente"
                          : i == 2 ? "gestor de ventanas"
                          : i == 3 ? "acción" : "acción";
        lane_draw_text(&u->draw, 36, y + 5, "DejaVu Sans 9",
                       lane_color_rgba(0.6, 0.62, 0.68, 1.0), title);
        lane_draw_text(&u->draw, 36, y + 19, FONT,
                       i == u->sel ? ctl_sel() : ctl_fg(), labels[i]);
        y += ROW_H + 8;
    }

    lane_draw_rect(&u->draw, 0, (double)h - STATUS_H, (double)w, STATUS_H,
                   ctl_row());
    lane_draw_text(&u->draw, 8, (double)h - STATUS_H + 5, "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0), u->status);
    lane_draw_flush_xcb(&u->draw);
}

static void ui_action(lane_ctl_ui *u, int row, int dir)
{
    switch (row) {
    case 0: lane_control_cycle_palette(&u->ctl, dir); break;
    case 1: lane_control_cycle_font(&u->ctl, dir); break;
    case 2: lane_control_cycle_wm(&u->ctl, dir); break;
    case 3:
        if (lane_control_apply(&u->ctl) == 0) {
            snprintf(u->status, sizeof u->status,
                     "guardado, lane-gen + SIGHUP enviados");
        } else {
            snprintf(u->status, sizeof u->status, "FALLO al guardar");
        }
        break;
    case 4: return;
    }
    ui_sync(u);
}

static void ui_click(lane_ctl_ui *u, int x, int y)
{
    for (int i = 0; i < ROWS; i++) {
        if (x >= u->quads[i][0] && x <= u->quads[i][0] + u->quads[i][2] &&
            y >= u->quads[i][1] && y <= u->quads[i][1] + u->quads[i][3]) {
            u->sel = i;
            ui_action(u, i, 1);
            return;
        }
    }
}

int main(int argc, char **argv)
{
    const char *disp = NULL, *conf = NULL, *gen_dir = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strcmp(argv[i], "-config") && i + 1 < argc) conf = argv[++i];
        else if (!strcmp(argv[i], "-gen-dir") && i + 1 < argc) gen_dir = argv[++i];
    }

    lane_ctl_ui u;
    memset(&u, 0, sizeof u);
    if (lane_control_open(&u.ctl, conf, gen_dir) != 0) return 1;
    if (lane_xwin_open_geom(&u.xw, disp, 0, 0, 420, 380,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0) {
        LANE_LOGE("lane-control", "no pude abrir la ventana");
        lane_control_close(&u.ctl);
        return 1;
    }
    lane_xwin_set_title(&u.xw, "lane-control");
    lane_xwin_set_class(&u.xw, "lane-control", "Lane-control");
    if (lane_draw_init_xcb(&u.draw, &u.xw) != 0) {
        lane_xwin_close(&u.xw);
        lane_control_close(&u.ctl);
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    ui_sync(&u);
    ui_draw(&u);

    xcb_connection_t *c = u.xw.c;
    int running = 1;
    while (running) {
        xcb_generic_event_t *ev = xcb_poll_for_event(c);
        if (!ev) {
            usleep(30000);
            continue;
        }
        int type = ev->response_type & 0x7f;
        if (type == XCB_KEY_PRESS) {
            xcb_key_press_event_t *kp = (xcb_key_press_event_t *)ev;
            unsigned keysym = 0;
            if (kstate)
                keysym = (unsigned)xkb_state_key_get_one_sym(kstate,
                                                             kp->detail);
            int ctrl = !!(kp->state & XCB_MOD_MASK_CONTROL);
            if (keysym == 'q' || keysym == 0xff1b ||
                (ctrl && (keysym == 'q' || keysym == 'Q'))) running = 0;
            else if (keysym == 0xff52) { u.sel = (u.sel + ROWS - 1) % ROWS; }
            else if (keysym == 0xff54) { u.sel = (u.sel + 1) % ROWS; }
            else if (keysym == 0xff51 || keysym == 0xff55)
                ui_action(&u, u.sel, -1);
            else if (keysym == 0xff53 || keysym == 0xff56 ||
                     keysym == 0xff0d || keysym == ' ')
                ui_action(&u, u.sel, 1);
            ui_draw(&u);
        } else if (type == XCB_BUTTON_PRESS) {
            xcb_button_press_event_t *bp = (xcb_button_press_event_t *)ev;
            if (bp->detail == 1) ui_click(&u, bp->event_x, bp->event_y);
            ui_draw(&u);
        } else if (type == XCB_EXPOSE) {
            ui_draw(&u);
        } else if (type == XCB_CLIENT_MESSAGE) {
            running = 0;
        }
        free(ev);
    }

    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    lane_draw_finish(&u.draw);
    lane_xwin_close(&u.xw);
    lane_control_close(&u.ctl);
    return 0;
}
