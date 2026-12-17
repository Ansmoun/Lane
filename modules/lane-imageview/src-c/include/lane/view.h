#ifndef LANE_IMAGEVIEW_H
#define LANE_IMAGEVIEW_H

#include "lane/draw.h"
#include "lane/svg.h"
#include "lane/xwin.h"

typedef struct {
    lane_xwin xw;
    lane_draw draw;
    char dir[1024];
    char **files;
    int nfiles, cap;
    int cur;
    cairo_surface_t *img;
    char status[128];
} lane_view;

int lane_view_open(lane_view *v, const char *disp, const char *dir,
                   int start, int win_w, int win_h);
int lane_view_load_current(lane_view *v);
void lane_view_step(lane_view *v, int delta);
void lane_view_draw(lane_view *v);
void lane_view_close(lane_view *v);

#endif
