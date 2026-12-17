#include "lane/log.h"
#include "lane/player.h"
#include "lane/xwin.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

#define OUT_W 480
#define OUT_H 270

static const char *VIDEO_EXT[] = { ".mp4", ".mkv", ".webm", ".avi",
                                   ".mov", ".m4v", NULL };

static int has_video_ext(const char *s)
{
    for (int i = 0; VIDEO_EXT[i]; i++) {
        size_t ls = strlen(s), lx = strlen(VIDEO_EXT[i]);
        if (ls >= lx && !strcasecmp(s + ls - lx, VIDEO_EXT[i])) return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *dir = ".";
    int duration_ms = 0, with_audio = 1, start = 0;
    int win_w = OUT_W + 16, win_h = OUT_H + 40;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strncmp(argv[i], "--duration-ms=", 14))
            duration_ms = atoi(argv[i] + 14);
        else if (!strncmp(argv[i], "--start=", 8)) start = atoi(argv[i] + 8);
        else if (!strcmp(argv[i], "--no-audio")) with_audio = 0;
        else if (argv[i][0] != '-') dir = argv[i];
    }

    char *files[256];
    int nfiles = 0;
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL && nfiles < 256) {
            if (de->d_name[0] == '.' || !has_video_ext(de->d_name)) continue;
            size_t need = strlen(dir) + strlen(de->d_name) + 2;
            files[nfiles] = malloc(need);
            if (!files[nfiles]) break;
            snprintf(files[nfiles], need, "%s/%s", dir, de->d_name);
            nfiles++;
        }
        closedir(d);
    }
    if (nfiles == 0) {
        fprintf(stderr, "lane-media: sin videos en %s\n", dir);
        return 2;
    }
    if (start < 0 || start >= nfiles) start = 0;

    lane_xwin xw;
    if (lane_xwin_open_geom(&xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0) {
        LANE_LOGE("lane-media", "no pude abrir la ventana");
        return 1;
    }
    lane_xwin_set_title(&xw, "lane-media");
    lane_xwin_set_class(&xw, "lane-media", "Lane-media");
    lane_draw draw;
    if (lane_draw_init_xcb(&draw, &xw) != 0) {
        lane_xwin_close(&xw);
        return 1;
    }

    lane_player p;
    if (lane_player_start(&p, files[start], OUT_W, OUT_H, with_audio) != 0) {
        LANE_LOGE("lane-media", "no pude decodificar %s", files[start]);
        lane_draw_finish(&draw);
        lane_xwin_close(&xw);
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    char status[512];
    snprintf(status, sizeof status, "%d/%d  %s", start + 1, nfiles,
             files[start]);
    int running = 1;
    long played_ms = 0;
    const long frame_ms = 40;
    while (running) {
        int r = lane_player_next_frame(&p, 0);
        if (r < 0) break;
        if (r > 0) {
            lane_draw_clear(&draw, lane_color_rgba(0, 0, 0, 1));
            lane_player_draw_frame(&p, &draw, 8, 8, OUT_W, OUT_H);
            lane_draw_rect(&draw, 8, (double)win_h - 26, (double)win_w - 16,
                           18, lane_color_rgba(0.13, 0.15, 0.19, 1.0));
            lane_draw_text(&draw, 12, (double)win_h - 23, "DejaVu Sans 10",
                           lane_color_rgba(0.75, 0.75, 0.75, 1.0), status);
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
            }
            free(ev);
        }
        usleep((useconds_t)(frame_ms * 1000));
        if (!p.paused) played_ms += frame_ms;
        if (duration_ms > 0 && played_ms >= duration_ms) running = 0;
    }

    lane_player_stop(&p);
    for (int i = 0; i < nfiles; i++) free(files[i]);
    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    lane_draw_finish(&draw);
    lane_xwin_close(&xw);
    return 0;
}
