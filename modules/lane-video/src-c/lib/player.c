#include "lane/player.h"
#include "lane/log.h"

#include <cairo/cairo.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void lane_player_kill(pid_t pid)
{
    if (pid <= 0) return;
    kill(pid, SIGTERM);
    int status;
    waitpid(pid, &status, 0);
}

int lane_player_start(lane_player *p, const char *file,
                      int out_w, int out_h, int with_audio)
{
    memset(p, 0, sizeof *p);
    p->dec_fd = -1;
    p->out_w = out_w;
    p->out_h = out_h;

    int fds[2];
    if (pipe(fds) != 0) return -1;

    char wh[64];
    snprintf(wh, sizeof wh, "%dx%d", out_w, out_h);

    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 1);
        close(fds[1]);
        execlp("ffmpeg", "ffmpeg", "-loglevel", "error", "-nostdin",
               "-i", file, "-f", "rawvideo", "-pix_fmt", "bgra",
               "-s", wh, "-", (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    p->dec_pid = pid;
    p->dec_fd = fds[0];

    if (with_audio) {
        pid_t ap = fork();
        if (ap == 0) {
            execlp("ffplay", "ffplay", "-nodisp", "-autoexit",
                   "-loglevel", "quiet", "-nostdin", file, (char *)NULL);
            _exit(127);
        }
        if (ap > 0) p->audio_pid = ap;
    }

    p->frame = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, out_w, out_h);
    if (cairo_surface_status(p->frame) != CAIRO_STATUS_SUCCESS) {
        lane_player_stop(p);
        return -1;
    }
    return 0;
}

int lane_player_next_frame(lane_player *p, double deadline_ms)
{
    if (p->dec_fd < 0 || p->eof) return -1;
    if (p->paused) return 0;

    size_t want = (size_t)p->out_w * p->out_h * 4;
    unsigned char *data = cairo_image_surface_get_data(p->frame);
    if (!data) return -1;
    cairo_surface_flush(p->frame);

    size_t got = 0;
    while (got < want) {
        ssize_t n = read(p->dec_fd, data + got, want - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            p->eof = 1;
            return -1;
        }
        if (n == 0) {
            p->eof = 1;
            return -1;
        }
        got += (size_t)n;
    }
    cairo_surface_mark_dirty(p->frame);
    (void)deadline_ms;
    return 1;
}

void lane_player_draw_frame(lane_player *p, lane_draw *d,
                            double x, double y, double dw, double dh)
{
    if (!p->frame) return;
    lane_draw_surface(d, p->frame, x, y, dw, dh);
}

void lane_player_toggle_pause(lane_player *p)
{
    p->paused = !p->paused;
}

void lane_player_stop(lane_player *p)
{
    lane_player_kill(p->audio_pid);
    p->audio_pid = 0;
    lane_player_kill(p->dec_pid);
    p->dec_pid = 0;
    if (p->dec_fd >= 0) close(p->dec_fd);
    p->dec_fd = -1;
    if (p->frame) cairo_surface_destroy(p->frame);
    p->frame = NULL;
}
