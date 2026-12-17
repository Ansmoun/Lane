#include "lane/termui.h"
#include "lane/log.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>
#include <utmp.h>

int lane_termui_open(lane_termui *u, const char *disp,
                     const char *font_desc, int win_w, int win_h)
{
    memset(u, 0, sizeof *u);
    if (lane_xwin_open_geom(&u->xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0)
        return -1;
    if (lane_xwin_set_title(&u->xw, "laneter") != 0 ||
        lane_xwin_set_class(&u->xw, "laneter", "Laneter") != 0)
        LANE_LOGW("laneter", "no pude poner título/clase");
    if (lane_draw_init_xcb(&u->draw, &u->xw) != 0) {
        lane_xwin_close(&u->xw);
        return -1;
    }

    double cw = 0, ch = 0;
    lane_draw_text_extent(&u->draw, font_desc, "M", &cw, &ch);
    if (cw < 2 || ch < 2) {
        cw = 8;
        ch = 16;
    }
    u->cw = cw;
    u->ch = ch;
    u->cols = (int)(win_w / cw);
    u->rows = (int)(win_h / ch);
    if (u->cols < 4) u->cols = 4;
    if (u->rows < 2) u->rows = 2;

    u->term = lane_term_new(u->cols, u->rows);
    if (!u->term) {
        lane_draw_finish(&u->draw);
        lane_xwin_close(&u->xw);
        return -1;
    }
    return 0;
}

int lane_termui_spawn(lane_termui *u, const char *shell)
{
    u->pty_master = posix_openpt(O_RDWR | O_NOCTTY);
    if (u->pty_master < 0) return -1;
    grantpt(u->pty_master);
    unlockpt(u->pty_master);

    char slave_path[128];
    if (ptsname_r(u->pty_master, slave_path, sizeof slave_path) != 0) {
        close(u->pty_master);
        u->pty_master = -1;
        return -1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(u->pty_master);
        u->pty_master = -1;
        return -1;
    }
    if (pid == 0) {
        int slave = open(slave_path, O_RDWR);
        if (slave < 0) _exit(126);
        setsid();
        if (ioctl(slave, TIOCSCTTY, NULL) != 0) _exit(126);
        struct winsize ws = {
            .ws_col = (unsigned short)u->cols,
            .ws_row = (unsigned short)u->rows,
        };
        ioctl(slave, TIOCSWINSZ, &ws);
        dup2(slave, 0);
        dup2(slave, 1);
        dup2(slave, 2);
        if (slave > 2) close(slave);
        setenv("TERM", "xterm-256color", 1);
        execl(shell, shell, (char *)NULL);
        execl("/bin/sh", "sh", (char *)NULL);
        _exit(127);
    }
    u->child = pid;
    return 0;
}

void lane_termui_draw(lane_termui *u)
{
    lane_draw_clear(&u->draw, lane_color_rgba(0.055, 0.066, 0.090, 1.0));
    lane_color fg = lane_color_rgba(0.90, 0.90, 0.90, 1.0);
    lane_color cur = lane_color_rgba(0.42, 0.62, 0.86, 1.0);
    char font[64] = "DejaVu Sans Mono 11";

    char line[1024];
    for (int r = 0; r < u->rows; r++) {
        if (lane_term_screen_row_text(u->term, r, line, sizeof line) > 0)
            lane_draw_text(&u->draw, 4.0, 2.0 + (double)r * u->ch, font, fg,
                           line);
    }

    int cr, cc;
    lane_term_cursor(u->term, &cr, &cc);
    if (lane_term_cursor_visible(u->term) && cr >= 0 && cr < u->rows &&
        cc >= 0 && cc < u->cols) {
        lane_draw_rect(&u->draw, 4.0 + (double)cc * u->cw,
                       2.0 + (double)cr * u->ch + 1.0,
                       u->cw - 1.0, u->ch - 3.0, cur);
    }
    lane_draw_flush_xcb(&u->draw);
}

void lane_termui_key(lane_termui *u, unsigned keysym, const char *text,
                     int ctrl)
{
    char seq[16];
    size_t n = 0;
    switch (keysym) {
    case 0xff0d: seq[n++] = '\r'; break;
    case 0xff08: seq[n++] = 0x7f; break;
    case 0xff09: seq[n++] = '\t'; break;
    case 0xff1b: seq[n++] = 0x1b; break;
    case 0xff51: n = (size_t)snprintf(seq, sizeof seq, "\x1b[D"); break;
    case 0xff52: n = (size_t)snprintf(seq, sizeof seq, "\x1b[A"); break;
    case 0xff53: n = (size_t)snprintf(seq, sizeof seq, "\x1b[C"); break;
    case 0xff54: n = (size_t)snprintf(seq, sizeof seq, "\x1b[B"); break;
    case 0xff50: n = (size_t)snprintf(seq, sizeof seq, "\x1b[H"); break;
    case 0xff57: n = (size_t)snprintf(seq, sizeof seq, "\x1b[F"); break;
    case 0xffff: n = (size_t)snprintf(seq, sizeof seq, "\x1b[3~"); break;
    default:
        if (ctrl && keysym >= 'a' && keysym <= 'z') {
            seq[n++] = (char)(keysym & 0x1f);
        } else if (text && *text) {
            n = strlen(text);
            if (n > sizeof seq - 1) n = sizeof seq - 1;
            memcpy(seq, text, n);
        } else {
            return;
        }
        break;
    }
    if (n > 0) lane_term_input(u->term, seq, n);
}

int lane_termui_resize(lane_termui *u, int win_w, int win_h)
{
    int cols = (int)(win_w / u->cw);
    int rows = (int)(win_h / u->ch);
    if (cols < 4) cols = 4;
    if (rows < 2) rows = 2;
    if (cols == u->cols && rows == u->rows) return 0;

    u->cols = cols;
    u->rows = rows;
    lane_term_resize(u->term, cols, rows);
    if (u->pty_master >= 0) {
        struct winsize ws = {
            .ws_col = (unsigned short)cols,
            .ws_row = (unsigned short)rows,
        };
        ioctl(u->pty_master, TIOCSWINSZ, &ws);
    }
    return 1;
}

void lane_termui_close(lane_termui *u)
{
    if (u->pty_master >= 0) close(u->pty_master);
    u->pty_master = -1;
    lane_term_free(u->term);
    u->term = NULL;
    lane_draw_finish(&u->draw);
    lane_xwin_close(&u->xw);
}
