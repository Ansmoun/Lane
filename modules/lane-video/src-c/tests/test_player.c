#include "lane/player.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define TW 64
#define TH 36

int main(void)
{
    int fds[2];
    assert(pipe(fds) == 0);

    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        close(fds[0]);
        unsigned char px[TW * TH * 4];
        for (int f = 0; f < 5; f++) {
            for (int i = 0; i < TW * TH; i++) {
                px[i * 4] = (unsigned char)f;
                px[i * 4 + 1] = 128;
                px[i * 4 + 2] = 200;
                px[i * 4 + 3] = 255;
            }
            size_t off = 0;
            while (off < sizeof px) {
                ssize_t n = write(fds[1], (char *)px + off, sizeof px - off);
                if (n <= 0) _exit(1);
                off += (size_t)n;
            }
        }
        close(fds[1]);
        _exit(0);
    }
    close(fds[1]);

    lane_player p;
    memset(&p, 0, sizeof p);
    p.dec_pid = pid;
    p.dec_fd = fds[0];
    p.out_w = TW;
    p.out_h = TH;
    p.frame = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, TW, TH);
    assert(cairo_surface_status(p.frame) == CAIRO_STATUS_SUCCESS);

    for (int i = 0; i < 5; i++)
        assert(lane_player_next_frame(&p, 0) == 1);
    assert(lane_player_next_frame(&p, 0) == -1);

    int status;
    waitpid(pid, &status, 0);

    lane_player_stop(&p);
    printf("test_player TODO OK\n");
    return 0;
}
