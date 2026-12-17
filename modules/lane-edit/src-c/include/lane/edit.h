#ifndef LANE_EDIT_APP_H
#define LANE_EDIT_APP_H

#include "lane/textarea.h"
#include "lane/draw.h"
#include "lane/xwin.h"

typedef struct {
    lane_xwin xw;
    lane_draw draw;
    lane_textarea ta;
    char path[1024];
    char status[1184];
} lane_edit;

int lane_edit_open(lane_edit *e, const char *disp, const char *path,
                   int win_w, int win_h);
void lane_edit_draw(lane_edit *e);
void lane_edit_key(lane_edit *e, unsigned keysym, const char *text, int ctrl);
void lane_edit_close(lane_edit *e);

#endif
