#ifndef LANE_CONTROL_H
#define LANE_CONTROL_H

#include "lane/conf.h"

typedef struct {
    char bg[16], fg[16], accent[16];
    const char *name;
} lane_palette_preset;

typedef struct {
    lane_conf cf;
    char path[1024];
    char gen_dir[1024];
    int pal_idx, font_idx, wm_idx;
} lane_control;

extern const lane_palette_preset LANE_PALETTES[];
extern const int LANE_NPALETTES;
extern const char *LANE_FONTS[];
extern const int LANE_NFONTS;
extern const char *LANE_WMS[];
extern const int LANE_NWMS;

int lane_control_open(lane_control *c, const char *conf_path,
                      const char *gen_dir);
void lane_control_cycle_palette(lane_control *c, int dir);
void lane_control_cycle_font(lane_control *c, int dir);
void lane_control_cycle_wm(lane_control *c, int dir);
int lane_control_save(lane_control *c);
int lane_control_apply(lane_control *c);
void lane_control_close(lane_control *c);

#endif
