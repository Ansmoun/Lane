#include "lane/conf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int lane_conf_load_text(lane_conf *cf, const char *text)
{
    cf->t = lane_toml_parse(text);
    return cf->t ? 0 : -1;
}

int lane_conf_load(lane_conf *cf, const char *path)
{
    char *text = NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 4 * 1024 * 1024) {
        fclose(f);
        return -1;
    }
    text = malloc((size_t)sz + 1);
    if (!text) {
        fclose(f);
        return -1;
    }
    size_t got = fread(text, 1, (size_t)sz, f);
    fclose(f);
    text[got] = '\0';
    int r = lane_conf_load_text(cf, text);
    free(text);
    return r;
}

void lane_conf_free(lane_conf *cf)
{
    if (!cf) return;
    lane_toml_free(cf->t);
    cf->t = NULL;
}

const char *lane_conf_str(const lane_conf *cf, const char *table, const char *key, const char *def)
{
    return lane_toml_str(cf->t, table, key, def);
}

long lane_conf_int(const lane_conf *cf, const char *table, const char *key, long def)
{
    return lane_toml_int(cf->t, table, key, def);
}

int lane_conf_bool(const lane_conf *cf, const char *table, const char *key, int def)
{
    return lane_toml_bool(cf->t, table, key, def);
}

int lane_conf_module_count(const lane_conf *cf)
{
    return lane_toml_arr_count(cf->t, "modules");
}

const char *lane_conf_module_name(const lane_conf *cf, int i)
{
    return lane_toml_arr_str(cf->t, "modules", i, "name", "?");
}

const char *lane_conf_module_cmd(const lane_conf *cf, int i)
{
    return lane_toml_arr_str(cf->t, "modules", i, "cmd", "");
}

int lane_conf_module_respawn(const lane_conf *cf, int i)
{
    return lane_toml_arr_bool(cf->t, "modules", i, "respawn", 1);
}

int lane_conf_set_module_cmd(lane_conf *cf, int idx, const char *cmd)
{
    if (!cf || !cf->t || idx < 0) return -1;
    char tb[32];
    snprintf(tb, sizeof tb, "modules.%d", idx);
    return lane_toml_set_str(cf->t, tb, "cmd", cmd ? cmd : "");
}

int lane_conf_add_module(lane_conf *cf, const char *name, const char *cmd,
                         int respawn)
{
    if (!cf || !cf->t || !name || !*name || !cmd || !*cmd) return -1;
    char tb[32];
    snprintf(tb, sizeof tb, "modules.%d", lane_toml_arr_count(cf->t, "modules"));
    if (lane_toml_set_str(cf->t, tb, "name", name) != 0) return -1;
    if (lane_toml_set_str(cf->t, tb, "cmd", cmd) != 0) return -1;
    return lane_toml_set_int(cf->t, tb, "respawn", respawn ? 1 : 0);
}

int lane_conf_set_str(lane_conf *cf, const char *table, const char *key,
                      const char *val)
{
    if (!cf || !cf->t) return -1;
    return lane_toml_set_str(cf->t, table, key, val);
}

int lane_conf_set_int(lane_conf *cf, const char *table, const char *key,
                      long val)
{
    if (!cf || !cf->t) return -1;
    return lane_toml_set_int(cf->t, table, key, val);
}

int lane_conf_write_text(const lane_conf *cf, lane_strbuf *out)
{
    if (!cf || !cf->t || !out) return -1;
    int n = lane_toml_table_count(cf->t);
    const char *empty = "";
    for (int i = 0; i < n; i++) {
        const char *name = lane_toml_table_name(cf->t, i);
        if (!name || !*name) continue;
        const char *dot = strrchr(name, '.');
        int is_arr = 0;
        char arrname[512];
        if (dot) {
            is_arr = 1;
            snprintf(arrname, sizeof arrname, "%.*s", (int)(dot - name), name);
        }
        if (lane_sb_add(out, "", 0)) return -1;
        if (is_arr) {
            if (lane_sb_addf(out, "[[%s]]\n", arrname)) return -1;
        } else {
            if (lane_sb_addf(out, "[%s]\n", name)) return -1;
        }
        int m = lane_toml_val_count(cf->t, name);
        for (int j = 0; j < m; j++) {
            const char *k = lane_toml_val_key(cf->t, name, j);
            int type = lane_toml_val_type(cf->t, name, j);
            if (!k) continue;
            if (type == LANE_TOML_INT) {
                if (lane_sb_addf(out, "%s = %ld\n", k, lane_toml_val_int(cf->t, name, j))) return -1;
            } else if (type == LANE_TOML_BOOL) {
                if (lane_sb_addf(out, "%s = %s\n", k, lane_toml_val_int(cf->t, name, j) ? "true" : "false")) return -1;
            } else {
                const char *s = lane_toml_val_str(cf->t, name, j);
                if (lane_sb_addf(out, "%s = \"%s\"\n", k, s ? s : empty)) return -1;
            }
        }
        if (lane_sb_add(out, "\n", 1)) return -1;
    }
    return 0;
}
