#include "lane/edit.h"
#include "lane/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *path = NULL;
    int duration_ms = 0;
    int win_w = 720, win_h = 480;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strncmp(argv[i], "--duration-ms=", 14))
            duration_ms = atoi(argv[i] + 14);
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            printf("uso: lane-edit [-display D] [archivo] "
                   "[--duration-ms=N]\n");
            return 0;
        } else if (argv[i][0] != '-') path = argv[i];
    }
    if (!path && argc > 1 && argv[argc - 1][0] != '-')
        path = argv[argc - 1];

    lane_edit e;
    if (lane_edit_open(&e, disp, path, win_w, win_h) != 0) {
        LANE_LOGE("lane-edit", "no pude abrir la ventana");
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    lane_edit_draw(&e);

    xcb_connection_t *c = e.xw.c;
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
            char text[16] = { 0 };
            int ctrl = !!(kp->state & XCB_MOD_MASK_CONTROL);
            if (kstate) {
                uint32_t ks = xkb_state_key_get_one_sym(kstate, kp->detail);
                keysym = (unsigned)ks;
                xkb_state_key_get_utf8(kstate, kp->detail, text, sizeof text);
            }
            if (ctrl && (keysym == 'q' || keysym == 'Q')) running = 0;
            else {
                lane_edit_key(&e, keysym, text, ctrl);
                lane_edit_draw(&e);
            }
        } else if (type == XCB_CONFIGURE_NOTIFY) {
            xcb_configure_notify_event_t *cn =
                (xcb_configure_notify_event_t *)ev;
            lane_xwin_resize(&e.xw, cn->width, cn->height);
            lane_draw_finish(&e.draw);
            lane_draw_init_xcb(&e.draw, &e.xw);
            lane_edit_draw(&e);
        } else if (type == XCB_EXPOSE) {
            lane_edit_draw(&e);
        } else if (type == XCB_CLIENT_MESSAGE) {
            running = 0;
        }
        free(ev);
    }

    lane_edit_close(&e);
    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    return 0;
}
