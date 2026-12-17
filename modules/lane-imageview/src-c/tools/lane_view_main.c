#include "lane/log.h"
#include "lane/view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *dir = ".";
    int start = 0, duration_ms = 0;
    int win_w = 720, win_h = 520;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strncmp(argv[i], "--start=", 8)) start = atoi(argv[i] + 8);
        else if (!strncmp(argv[i], "--duration-ms=", 14))
            duration_ms = atoi(argv[i] + 14);
        else if (argv[i][0] != '-') dir = argv[i];
    }

    lane_view v;
    if (lane_view_open(&v, disp, dir, start, win_w, win_h) != 0) {
        LANE_LOGE("lane-imageview", "no pude abrir la ventana");
        return 1;
    }
    lane_view_load_current(&v);
    lane_view_draw(&v);

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    xcb_connection_t *c = v.xw.c;
    int running = 1;
    long waited = 0;
    while (running) {
        xcb_generic_event_t *ev = xcb_poll_for_event(c);
        if (!ev) {
            if (duration_ms > 0) {
                usleep(20000);
                waited += 20;
                if (waited >= duration_ms) running = 0;
            } else {
                usleep(50000);
            }
            continue;
        }
        int type = ev->response_type & 0x7f;
        if (type == XCB_KEY_PRESS) {
            xcb_key_press_event_t *kp = (xcb_key_press_event_t *)ev;
            unsigned keysym = 0;
            if (kstate)
                keysym = (unsigned)xkb_state_key_get_one_sym(kstate,
                                                             kp->detail);
            if (keysym == 'q' || keysym == 0xff1b) running = 0;
            else if (keysym == 0xff51 || keysym == 0xff55) lane_view_step(&v, -1);
            else if (keysym == 0xff53 || keysym == 0xff56) lane_view_step(&v, 1);
            if (running) lane_view_draw(&v);
        } else if (type == XCB_CONFIGURE_NOTIFY) {
            xcb_configure_notify_event_t *cn =
                (xcb_configure_notify_event_t *)ev;
            lane_xwin_resize(&v.xw, cn->width, cn->height);
            lane_draw_finish(&v.draw);
            lane_draw_init_xcb(&v.draw, &v.xw);
            lane_view_load_current(&v);
            lane_view_draw(&v);
        } else if (type == XCB_EXPOSE) {
            lane_view_draw(&v);
        } else if (type == XCB_CLIENT_MESSAGE) {
            running = 0;
        }
        free(ev);
    }

    lane_view_close(&v);
    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    return 0;
}
