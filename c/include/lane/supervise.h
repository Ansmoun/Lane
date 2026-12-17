#ifndef LANE_SUPERVISE_H
#define LANE_SUPERVISE_H

#include <sys/types.h>
#include "lane/conf.h"

typedef struct lane_supervisor lane_supervisor;

lane_supervisor *lane_supervisor_new(void);
void lane_supervisor_free(lane_supervisor *s);
int lane_supervisor_add(lane_supervisor *s, const char *name, const char *cmd, int respawn);
int lane_supervisor_start(lane_supervisor *s);
int lane_supervisor_reap(lane_supervisor *s, long now_ms);
int lane_supervisor_due(lane_supervisor *s, long now_ms);
int lane_supervisor_stop_all(lane_supervisor *s);
int lane_supervisor_alive(const lane_supervisor *s, const char *name);
int lane_supervisor_set_cmd(lane_supervisor *s, const char *name,
                            const char *cmd, int respawn);
int lane_supervisor_remove(lane_supervisor *s, const char *name);
pid_t lane_supervisor_pid(const lane_supervisor *s, const char *name);
int lane_supervisor_start_one(lane_supervisor *s, const char *name);
int lane_supervisor_count(const lane_supervisor *s);
const char *lane_supervisor_name(const lane_supervisor *s, int i);
int lane_supervisor_count_alive(const lane_supervisor *s);

#endif
