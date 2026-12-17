#ifndef LANE_GEN_H
#define LANE_GEN_H

#include "lane/conf.h"
#include "lane/strbuf.h"

int lane_gen_tint2(const lane_conf *cf, lane_strbuf *out);
int lane_gen_rofi(const lane_conf *cf, lane_strbuf *out);
int lane_gen_dunst(const lane_conf *cf, lane_strbuf *out);
int lane_gen_xfe(const lane_conf *cf, lane_strbuf *out);

#endif
