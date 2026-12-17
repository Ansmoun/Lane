#ifndef LANE_CONF_H
#define LANE_CONF_H

#include "lane/strbuf.h"
#include "lane/toml.h"

typedef struct {
    lane_toml *t;
} lane_conf;

int lane_conf_load(lane_conf *cf, const char *path);
int lane_conf_load_text(lane_conf *cf, const char *text);
void lane_conf_free(lane_conf *cf);

const char *lane_conf_str(const lane_conf *cf, const char *table, const char *key, const char *def);
long lane_conf_int(const lane_conf *cf, const char *table, const char *key, long def);
int lane_conf_bool(const lane_conf *cf, const char *table, const char *key, int def);

int lane_conf_module_count(const lane_conf *cf);
const char *lane_conf_module_name(const lane_conf *cf, int i);
const char *lane_conf_module_cmd(const lane_conf *cf, int i);
int lane_conf_module_respawn(const lane_conf *cf, int i);

int lane_conf_set_module_cmd(lane_conf *cf, int idx, const char *cmd);
int lane_conf_add_module(lane_conf *cf, const char *name, const char *cmd,
                         int respawn);
int lane_conf_set_str(lane_conf *cf, const char *table, const char *key,
                      const char *val);
int lane_conf_set_int(lane_conf *cf, const char *table, const char *key,
                      long val);
int lane_conf_write_text(const lane_conf *cf, lane_strbuf *out);

#endif
