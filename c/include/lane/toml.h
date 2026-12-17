#ifndef LANE_TOML_H
#define LANE_TOML_H

#include <stddef.h>

typedef struct lane_toml lane_toml;

lane_toml *lane_toml_parse(const char *text);
void lane_toml_free(lane_toml *t);

const char *lane_toml_str(const lane_toml *t, const char *table, const char *key, const char *def);
long lane_toml_int(const lane_toml *t, const char *table, const char *key, long def);
int lane_toml_bool(const lane_toml *t, const char *table, const char *key, int def);
int lane_toml_arr_count(const lane_toml *t, const char *name);
const char *lane_toml_arr_str(const lane_toml *t, const char *name, int idx, const char *key, const char *def);
long lane_toml_arr_int(const lane_toml *t, const char *name, int idx, const char *key, long def);
int lane_toml_arr_bool(const lane_toml *t, const char *name, int idx, const char *key, int def);

#define LANE_TOML_STR  0
#define LANE_TOML_INT  1
#define LANE_TOML_BOOL 2

int lane_toml_set_str(lane_toml *t, const char *table, const char *key,
                      const char *val);
int lane_toml_set_int(lane_toml *t, const char *table, const char *key,
                      long val);
int lane_toml_table_count(const lane_toml *t);
const char *lane_toml_table_name(const lane_toml *t, int i);
int lane_toml_val_count(const lane_toml *t, const char *table);
const char *lane_toml_val_key(const lane_toml *t, const char *table, int i);
int lane_toml_val_type(const lane_toml *t, const char *table, int i);
const char *lane_toml_val_str(const lane_toml *t, const char *table, int i);
long lane_toml_val_int(const lane_toml *t, const char *table, int i);

#endif
