#include "lane/log.h"
#include "lane/player.h"
#include "lane/xwin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

#define OUT_W 480
#define OUT_H 270

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *file = NULL;
    int duration_ms = 0, with_audio = 1;
    int win_w = OUT_W + 16, win_h = OUT_H + 40;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strncmp(argv[i], "--duration-ms=", 14))
            duration_ms = atoi(argv[i] + 14);
        else if (!strcmp(argv[i], "--no-audio")) with_audio = 0;
        else if (argv[i][0] != '-') file = argv[i];
    }
    if (!file || !*file) {
        fprintf(stderr, "uso: lane-video [-display D] <archivo> "
                        "[--duration-ms=N] [--no-audio]\n");
        return 2;
    }

    lane_xwin xw;
    if (lane_xwin_open_geom(&xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0) {
        LANE_LOGE("lane-video", "no pude abrir la ventana");
        return 1;
    }
    lane_xwin_set_title(&xw, "lane-video");
    lane_xwin_set_class(&xw, "lane-video", "Lane-video");
    lane_draw draw;
    if (lane_draw_init_xcb(&draw, &xw) != 0) {
        lane_xwin_close(&xw);
        return 1;
    }

    lane_player p;
    if (lane_player_start(&p, file, OUT_W, OUT_H, with_audio) != 0) {
        LANE_LOGE("lane-video", "no pude decodificar %s", file);
        lane_draw_finish(&draw);
        lane_xwin_close(&xw);
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    int running = 1;
    long played_ms = 0;
    const long frame_ms = 40;
    while (running) {
        int r = lane_player_next_frame(&p, 0);
        if (r < 0) break;
        if (r > 0) {
            lane_draw_clear(&draw, lane_color_rgba(0, 0, 0, 1));
            lane_player_draw_frame(&p, &draw, 8, 8, OUT_W, OUT_H);
            lane_draw_rect(&draw, 8, (double)win_h - 26, (double)win_w - 16, 18,
                           lane_color_rgba(0.13, 0.15, 0.19, 1.0));
            lane_draw_text(&draw, 12, (double)win_h - 23, "DejaVu Sans 10",
                           lane_color_rgba(0.75, 0.75, 0.75, 1.0),
                           p.paused ? "[pausa] espacio reanuda, q sale"
                                    : "espacio pausa, q sale");
            lane_draw_flush_xcb(&draw);
        }
        xcb_generic_event_t *ev;
        while ((ev = xcb_poll_for_event(xw.c)) != NULL) {
            int type = ev->response_type & 0x7f;
            if (type == XCB_KEY_PRESS) {
                xcb_key_press_event_t *kp = (xcb_key_press_event_t *)ev;
                unsigned keysym = 0;
                if (kstate)
                    keysym = (unsigned)xkb_state_key_get_one_sym(kstate,
                                                                 kp->detail);
                if (keysym == 'q' || keysym == 0xff1b) running = 0;
                else if (keysym == ' ') lane_player_toggle_pause(&p);
            } else if (type == XCB_CLIENT_MESSAGE) {
                running = 0;
            } else if (type == XCB_EXPOSE) {
                lane_player_draw_frame(&p, &draw, 8, 8, OUT_W, OUT_H);
                lane_draw_flush_xcb(&draw);
            }
            free(ev);
        }
        usleep((useconds_t)(frame_ms * 1000));
        if (!p.paused) played_ms += frame_ms;
        if (duration_ms > 0 && played_ms >= duration_ms) running = 0;
    }

    lane_player_stop(&p);
    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    lane_draw_finish(&draw);
    lane_xwin_close(&xw);
    return 0;
}
