#include "lane/log.h"
#include "lane/loop.h"
#include "lane/termui.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

#define LANE_TERM_FONT "DejaVu Sans Mono 11"

typedef struct {
    lane_termui u;
    lane_loop *loop;
    struct xkb_state *kstate;
} laneter_app;

static void laneter_pump_pty(laneter_app *app)
{
    char buf[4096];
    ssize_t n = read(app->u.pty_master, buf, sizeof buf);
    if (n <= 0) {
        lane_loop_quit(app->loop);
        return;
    }
    lane_term_input(app->u.term, buf, (size_t)n);
    char out[256];
    size_t m;
    while ((m = lane_term_output(app->u.term, out, sizeof out)) > 0) {
        ssize_t wr = write(app->u.pty_master, out, m);
        (void)wr;
    }
    lane_termui_draw(&app->u);
}

static void laneter_on_pty(lane_loop *l, int fd, void *ud)
{
    (void)fd;
    (void)l;
    laneter_pump_pty((laneter_app *)ud);
}

static void laneter_on_x(lane_loop *l, int fd, void *ud)
{
    (void)fd;
    (void)l;
    laneter_app *app = ud;
    lane_termui *u = &app->u;
    xcb_generic_event_t *ev;
    while ((ev = xcb_poll_for_event(u->xw.c)) != NULL) {
        int type = ev->response_type & 0x7f;
        if (type == XCB_KEY_PRESS) {
            xcb_key_press_event_t *kp = (xcb_key_press_event_t *)ev;
            unsigned keysym = 0;
            char text[16] = { 0 };
            int ctrl = !!(kp->state & XCB_MOD_MASK_CONTROL);
            if (app->kstate) {
                uint32_t ks = xkb_state_key_get_one_sym(app->kstate,
                                                        kp->detail);
                keysym = (unsigned)ks;
                xkb_state_key_get_utf8(app->kstate, kp->detail, text,
                                       sizeof text);
            }
            lane_termui_key(u, keysym, text, ctrl);
            char out[256];
            size_t m;
            while ((m = lane_term_output(u->term, out, sizeof out)) > 0) {
                ssize_t wr = write(u->pty_master, out, m);
                (void)wr;
            }
            lane_termui_draw(u);
        } else if (type == XCB_CONFIGURE_NOTIFY) {
            xcb_configure_notify_event_t *cn =
                (xcb_configure_notify_event_t *)ev;
            if (lane_termui_resize(u, cn->width, cn->height))
                lane_termui_draw(u);
        } else if (type == XCB_EXPOSE) {
            lane_termui_draw(u);
        } else if (type == XCB_CLIENT_MESSAGE) {
            lane_loop_quit(l);
        }
        free(ev);
    }
}

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *shell = getenv("SHELL");
    if (!shell || !*shell) shell = "/bin/sh";
    int win_w = 800, win_h = 480;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strcmp(argv[i], "-shell") && i + 1 < argc) shell = argv[++i];
        else if (!strncmp(argv[i], "-geometry=", 10)) {
            int w = 0, h = 0;
            if (sscanf(argv[i] + 10, "%dx%d", &w, &h) == 2 && w > 0 && h > 0) {
                win_w = w;
                win_h = h;
            }
        }
    }

    laneter_app app;
    memset(&app, 0, sizeof app);
    if (lane_termui_open(&app.u, disp, LANE_TERM_FONT, win_w, win_h) != 0) {
        LANE_LOGE("laneter", "no pude abrir la ventana");
        return 1;
    }
    if (lane_termui_spawn(&app.u, shell) != 0) {
        LANE_LOGE("laneter", "no pude lanzar %s", shell);
        lane_termui_close(&app.u);
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    app.kstate = kmap ? xkb_state_new(kmap) : NULL;

    lane_loop *l = lane_loop_new();
    app.loop = l;
    lane_loop_add_fd(l, app.u.pty_master, 0x001, laneter_on_pty, &app);
    lane_loop_add_fd(l, lane_xwin_fd(&app.u.xw), 0x001, laneter_on_x, &app);

    lane_termui_draw(&app.u);
    lane_loop_run(l);

    lane_loop_free(l);
    if (app.kstate) xkb_state_unref(app.kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    lane_termui_close(&app.u);
    return 0;
}
