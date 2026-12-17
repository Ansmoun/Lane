#ifndef LANE_PLAYER_H
#define LANE_PLAYER_H

#include "lane/draw.h"

typedef struct {
    pid_t dec_pid;
    int dec_fd;
    pid_t audio_pid;
    int out_w, out_h;
    cairo_surface_t *frame;
    int paused;
    int eof;
} lane_player;

int lane_player_start(lane_player *p, const char *file,
                      int out_w, int out_h, int with_audio);
int lane_player_next_frame(lane_player *p, double deadline_ms);
void lane_player_draw_frame(lane_player *p, lane_draw *d,
                            double x, double y, double dw, double dh);
void lane_player_toggle_pause(lane_player *p);
void lane_player_stop(lane_player *p);

#endif
