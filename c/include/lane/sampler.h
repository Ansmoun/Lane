#ifndef LANE_SAMPLER_H
#define LANE_SAMPLER_H

#include <stddef.h>
#include "lane/strbuf.h"

typedef struct {
    const char *root;
} lane_sampler_env;

int lane_sampler_battery(const lane_sampler_env *env, lane_strbuf *out, const char *accent);
int lane_sampler_cpu(const lane_sampler_env *env, lane_strbuf *out, const char *accent, long *state);
int lane_sampler_mem(const lane_sampler_env *env, lane_strbuf *out, const char *accent);
int lane_sampler_net(const lane_sampler_env *env, lane_strbuf *out, const char *accent, long long *state);

#endif
