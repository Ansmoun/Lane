#include "lane/vterm.h"
#include "lane/log.h"

#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

typedef struct {
    lane_term *term;
    int pty_master;
    pid_t child;
} laneter_session;

int main(int argc, char **argv)
{
    int cols = argc > 1 ? atoi(argv[1]) : 80;
    int rows = argc > 2 ? atoi(argv[2]) : 24;

    laneter_session s = {0};
    s.term = lane_term_new(cols, rows);
    if (!s.term) {
        LANE_LOGE("laneter", "no pude crear la terminal");
        return 1;
    }

    s.pty_master = posix_openpt(O_RDWR | O_NOCTTY);
    if (s.pty_master < 0) {
        LANE_LOGE("laneter", "sin pty");
        return 1;
    }
    grantpt(s.pty_master);
    unlockpt(s.pty_master);
    char slave_path[128];
    ptsname_r(s.pty_master, slave_path, sizeof slave_path);

    pid_t pid = fork();
    if (pid == 0) {
        int slave = open(slave_path, O_RDWR);
        if (slave < 0) _exit(126);
        setsid();
        ioctl(slave, TIOCSCTTY, NULL);
        dup2(slave, 0);
        dup2(slave, 1);
        dup2(slave, 2);
        if (slave > 2) close(slave);
        execl("/bin/sh", "sh", "-c", "echo laneter-ok", (char *)NULL);
        _exit(127);
    }
    s.child = pid;

    char buf[4096];
    int saw_ok = 0;
    for (int i = 0; i < 100 && !saw_ok; i++) {
        struct pollfd pf = { .fd = s.pty_master, .events = POLLIN, .revents = 0 };
        int pr = poll(&pf, 1, 100);
        if (pr > 0) {
            ssize_t r = read(s.pty_master, buf, sizeof buf);
            if (r > 0) {
                lane_term_input(s.term, buf, (size_t)r);
                char cell[16];
                if (lane_term_screen_cell_text(s.term, 0, 0, cell, sizeof cell) > 0)
                    saw_ok = (cell[0] == 'l');
            }
        }
    }
    int rc = saw_ok ? 0 : 1;
    lane_term_free(s.term);
    close(s.pty_master);
    return rc;
}
