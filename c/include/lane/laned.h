#ifndef LANE_LANED_H
#define LANE_LANED_H

#include "lane/conf.h"
#include "lane/supervise.h"

int laned_run(const char *conf_path, int volatile *stop);

int laned_apply_conf(lane_supervisor *sv, lane_conf *cf);

#endif
