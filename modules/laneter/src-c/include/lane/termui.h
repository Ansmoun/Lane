#ifndef LANE_TERMUI_H
#define LANE_TERMUI_H

#include "lane/draw.h"
#include "lane/vterm.h"

typedef struct {
    lane_xwin xw;
    lane_draw draw;
    lane_term *term;
    int pty_master;
    pid_t child;
    double cw, ch;
    int cols, rows;
} lane_termui;

int lane_termui_open(lane_termui *u, const char *disp,
                     const char *font_desc, int win_w, int win_h);
int lane_termui_spawn(lane_termui *u, const char *shell);
void lane_termui_draw(lane_termui *u);
void lane_termui_key(lane_termui *u, unsigned keysym, const char *text,
                     int ctrl);
int lane_termui_resize(lane_termui *u, int win_w, int win_h);
void lane_termui_close(lane_termui *u);

#endif
