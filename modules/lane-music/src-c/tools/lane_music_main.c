#include "lane/log.h"
#include "lane/draw.h"
#include "lane/xwin.h"

#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include <xcb/xcb.h>

static const char *AUDIO_EXT[] = { ".mp3", ".flac", ".ogg", ".wav",
                                   ".m4a", ".opus", NULL };

static int has_audio_ext(const char *s)
{
    for (int i = 0; AUDIO_EXT[i]; i++) {
        size_t ls = strlen(s), lx = strlen(AUDIO_EXT[i]);
        if (ls >= lx && !strcasecmp(s + ls - lx, AUDIO_EXT[i])) return 1;
    }
    return 0;
}

#define MAX_TRACKS 256

typedef struct {
    lane_xwin xw;
    lane_draw draw;
    char *tracks[MAX_TRACKS];
    int ntracks, cur;
    pid_t play_pid;
    char status[256];
} lane_music;

static void lane_music_stop_playback(lane_music *m)
{
    if (m->play_pid > 0) {
        kill(m->play_pid, SIGTERM);
        int st;
        waitpid(m->play_pid, &st, 0);
        m->play_pid = 0;
    }
}

static void lane_music_play(lane_music *m)
{
    lane_music_stop_playback(m);
    pid_t pid = fork();
    if (pid == 0) {
        execlp("ffplay", "ffplay", "-nodisp", "-autoexit", "-loglevel",
               "quiet", "-nostdin", m->tracks[m->cur], (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        m->play_pid = pid;
        snprintf(m->status, sizeof m->status, "reproduciendo");
    } else {
        m->play_pid = 0;
        snprintf(m->status, sizeof m->status, "ffplay no disponible");
    }
}

static int lane_music_open(lane_music *m, const char *disp, const char *dir,
                           int win_w, int win_h)
{
    memset(m, 0, sizeof *m);
    if (lane_xwin_open_geom(&m->xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0)
        return -1;
    lane_xwin_set_title(&m->xw, "lane-music");
    lane_xwin_set_class(&m->xw, "lane-music", "Lane-music");
    if (lane_draw_init_xcb(&m->draw, &m->xw) != 0) {
        lane_xwin_close(&m->xw);
        return -1;
    }
    DIR *d = opendir(dir);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL && m->ntracks < MAX_TRACKS) {
            if (de->d_name[0] == '.' || !has_audio_ext(de->d_name)) continue;
            size_t need = strlen(dir) + strlen(de->d_name) + 2;
            m->tracks[m->ntracks] = malloc(need);
            if (!m->tracks[m->ntracks]) break;
            snprintf(m->tracks[m->ntracks], need, "%s/%s", dir, de->d_name);
            m->ntracks++;
        }
        closedir(d);
    }
    snprintf(m->status, sizeof m->status, "%d pistas", m->ntracks);
    return 0;
}

static void lane_music_draw(lane_music *m)
{
    int w = m->draw.w, h = m->draw.h;
    lane_draw_clear(&m->draw, lane_color_rgba(0.055, 0.066, 0.090, 1.0));
    lane_color fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    lane_color sel = lane_color_rgba(0.42, 0.62, 0.86, 1.0);
    for (int i = 0; i < m->ntracks && i < (h - 30) / 20; i++) {
        const char *slash = strrchr(m->tracks[i], '/');
        const char *name = slash ? slash + 1 : m->tracks[i];
        if (i == m->cur) {
            lane_draw_rect(&m->draw, 4, 4 + (double)i * 20, (double)w - 8, 20,
                           lane_color_rgba(0.16, 0.20, 0.28, 1.0));
            lane_draw_text(&m->draw, 12, 8 + (double)i * 20,
                           "DejaVu Sans 11", sel, name);
        } else {
            lane_draw_text(&m->draw, 12, 8 + (double)i * 20,
                           "DejaVu Sans 11", fg, name);
        }
    }
    lane_draw_rect(&m->draw, 0, (double)h - 22, (double)w, 22,
                   lane_color_rgba(0.13, 0.15, 0.19, 1.0));
    lane_draw_text(&m->draw, 8, (double)h - 18, "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0), m->status);
    lane_draw_text(&m->draw, (double)w - 210, (double)h - 18,
                   "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0),
                   "\xe2\x86\x91/\xe2\x86\x93 elegir  enter oir  q salir");
    lane_draw_flush_xcb(&m->draw);
}

static void lane_music_close(lane_music *m)
{
    lane_music_stop_playback(m);
    for (int i = 0; i < m->ntracks; i++) free(m->tracks[i]);
    lane_draw_finish(&m->draw);
    lane_xwin_close(&m->xw);
}

int main(int argc, char **argv)
{
    const char *disp = NULL;
    const char *dir = ".";
    int duration_ms = 0;
    int win_w = 480, win_h = 420;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-display") && i + 1 < argc) disp = argv[++i];
        else if (!strncmp(argv[i], "--duration-ms=", 14))
            duration_ms = atoi(argv[i] + 14);
        else if (argv[i][0] != '-') dir = argv[i];
    }

    lane_music m;
    if (lane_music_open(&m, disp, dir, win_w, win_h) != 0) {
        LANE_LOGE("lane-music", "no pude abrir la ventana");
        return 1;
    }

    struct xkb_context *kctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *kmap = xkb_keymap_new_from_names(kctx, NULL,
                                   XKB_KEYMAP_COMPILE_NO_FLAGS);
    struct xkb_state *kstate = kmap ? xkb_state_new(kmap) : NULL;

    lane_music_draw(&m);
    xcb_connection_t *c = m.xw.c;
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
            else if (keysym == 0xff52 && m.cur > 0) m.cur--;
            else if (keysym == 0xff54 && m.cur < m.ntracks - 1) m.cur++;
            else if (keysym == 0xff0d && m.ntracks > 0) lane_music_play(&m);
            lane_music_draw(&m);
        } else if (type == XCB_EXPOSE) {
            lane_music_draw(&m);
        } else if (type == XCB_CLIENT_MESSAGE) {
            running = 0;
        }
        free(ev);
    }

    lane_music_close(&m);
    if (kstate) xkb_state_unref(kstate);
    if (kmap) xkb_keymap_unref(kmap);
    if (kctx) xkb_context_unref(kctx);
    return 0;
}
