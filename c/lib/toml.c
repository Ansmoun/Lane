#include "lane/toml.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { LTV_STR, LTV_INT, LTV_BOOL } lane_toml_kind;

typedef struct {
    char *key;
    lane_toml_kind type;
    char *s;
    long i;
} lane_toml_val;

typedef struct {
    char *name;
    lane_toml_val *vals;
    int n, cap;
} lane_toml_table;

struct lane_toml {
    lane_toml_table *tables;
    int n, cap;
};

static lane_toml_table *lane_toml_table_new(lane_toml *t, const char *name)
{
    if (t->n == t->cap) {
        int cap = t->cap ? t->cap * 2 : 8;
        lane_toml_table *nt = realloc(t->tables, (size_t)cap * sizeof *nt);
        if (!nt) return NULL;
        t->tables = nt;
        t->cap = cap;
    }
    lane_toml_table *tb = &t->tables[t->n++];
    tb->name = strdup(name);
    tb->vals = NULL;
    tb->n = 0;
    tb->cap = 0;
    return tb->name ? tb : NULL;
}

void lane_toml_free(lane_toml *t)
{
    if (!t) return;
    for (int i = 0; i < t->n; i++) {
        for (int j = 0; j < t->tables[i].n; j++) {
            free(t->tables[i].vals[j].key);
            free(t->tables[i].vals[j].s);
        }
        free(t->tables[i].vals);
        free(t->tables[i].name);
    }
    free(t->tables);
    free(t);
}

static lane_toml_val *lane_toml_val_new(lane_toml_table *tb, const char *key)
{
    for (int i = 0; i < tb->n; i++)
        if (!strcmp(tb->vals[i].key, key)) return &tb->vals[i];
    if (tb->n == tb->cap) {
        int cap = tb->cap ? tb->cap * 2 : 8;
        lane_toml_val *nv = realloc(tb->vals, (size_t)cap * sizeof *nv);
        if (!nv) return NULL;
        tb->vals = nv;
        tb->cap = cap;
    }
    lane_toml_val *v = &tb->vals[tb->n++];
    v->key = strdup(key);
    v->s = NULL;
    v->i = 0;
    v->type = LTV_STR;
    return v;
}

static char *lane_toml_unescape(const char *s, size_t len)
{
    char *out = malloc(len + 1);
    if (!out) return NULL;
    size_t o = 0;
    for (size_t i = 0; i < len && o < len; i++) {
        if (s[i] == '\\' && i + 1 < len) {
            char c = s[++i];
            switch (c) {
            case 'n': out[o++] = '\n'; break;
            case 't': out[o++] = '\t'; break;
            case '"': out[o++] = '"'; break;
            case '\\': out[o++] = '\\'; break;
            default: out[o++] = c; break;
            }
        } else {
            out[o++] = s[i];
        }
    }
    out[o] = '\0';
    return out;
}

lane_toml *lane_toml_parse(const char *text)
{
    lane_toml *t = calloc(1, sizeof *t);
    if (!t) return NULL;

    lane_toml_table *cur = lane_toml_table_new(t, "");
    if (!cur) {
        free(t);
        return NULL;
    }

    char line[4096];
    size_t tlen = 0;
    const char *p = text;
    int ok = 1;

    while (ok && *p) {
        tlen = 0;
        while (*p && *p != '\n' && tlen < sizeof line - 1) line[tlen++] = *p++;
        if (*p == '\n') p++;
        line[tlen] = '\0';

        char *s = line;
        while (*s == ' ' || *s == '\t' || *s == '\r') s++;
        if (!*s || *s == '#') continue;

        char *hash = strchr(s, '#');
        if (hash && hash != s) {
            char *q = NULL;
            for (char *c = s; *c; c++) {
                if (*c == '"') q = (q == NULL) ? c : NULL;
                if (c == hash && q == NULL) {
                    *c = '\0';
                    break;
                }
            }
        }

        if (*s == '[') {
            char *end = strchr(s, ']');
            if (!end) {
                ok = 0;
                break;
            }
            *end = '\0';
            char *name = s + 1;
            int is_arr = 0;
            if (name[0] == '[') {
                is_arr = 1;
                name++;
                if (end > name && end[-1] == ']') end[-1] = '\0';
            }
            char *trim = end;
            (void)trim;
            while (*name == ' ') name++;
            char *nmend = name + strlen(name);
            while (nmend > name && (nmend[-1] == ' ' || nmend[-1] == '\r')) *--nmend = '\0';
            if (!*name) {
                ok = 0;
                break;
            }
            char full[512];
            if (is_arr)
                snprintf(full, sizeof full, "%s.%d", name, lane_toml_arr_count(t, name));
            else
                snprintf(full, sizeof full, "%s", name);
            cur = lane_toml_table_new(t, full);
            if (!cur) {
                ok = 0;
                break;
            }
            continue;
        }

        char *eq = strchr(s, '=');
        if (!eq) {
            ok = 0;
            break;
        }
        *eq = '\0';
        char *key = s;
        char *kend = eq;
        while (kend > key && (kend[-1] == ' ' || kend[-1] == '\t')) *--kend = '\0';
        while (*key == ' ' || *key == '\t') key++;
        char *val = eq + 1;
        while (*val == ' ' || *val == '\t') val++;
        char *vend = val + strlen(val);
        while (vend > val && (vend[-1] == ' ' || vend[-1] == '\t' || vend[-1] == '\r')) *--vend = '\0';

        if (!*key || !*val) {
            ok = 0;
            break;
        }

        lane_toml_val *v = lane_toml_val_new(cur, key);
        if (!v) {
            ok = 0;
            break;
        }
        if (*val == '"') {
            char *close = strrchr(val, '"');
            if (close == val) {
                ok = 0;
                break;
            }
            free(v->s);
            v->s = lane_toml_unescape(val + 1, (size_t)(close - val - 1));
            v->type = LTV_STR;
            if (!v->s) {
                ok = 0;
                break;
            }
        } else if (!strcmp(val, "true") || !strcmp(val, "false")) {
            v->type = LTV_BOOL;
            v->i = (*val == 't');
        } else {
            char *end = NULL;
            long i = strtol(val, &end, 10);
            if (end && end != val && (*end == '\0' || *end == '.')) {
                v->type = LTV_INT;
                v->i = i;
            } else {
                ok = 0;
                break;
            }
        }
    }

    if (!ok) {
        lane_toml_free(t);
        return NULL;
    }
    return t;
}

static const lane_toml_table *lane_toml_find(const lane_toml *t, const char *name)
{
    if (!t) return NULL;
    for (int i = 0; i < t->n; i++)
        if (!strcmp(t->tables[i].name, name)) return &t->tables[i];
    return NULL;
}

static const lane_toml_val *lane_toml_find_val(const lane_toml *t, const char *table, const char *key)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    if (!tb) return NULL;
    for (int i = 0; i < tb->n; i++)
        if (!strcmp(tb->vals[i].key, key)) return &tb->vals[i];
    return NULL;
}

const char *lane_toml_str(const lane_toml *t, const char *table, const char *key, const char *def)
{
    const lane_toml_val *v = lane_toml_find_val(t, table, key);
    if (v && v->type == LTV_STR) return v->s;
    return def;
}

long lane_toml_int(const lane_toml *t, const char *table, const char *key, long def)
{
    const lane_toml_val *v = lane_toml_find_val(t, table, key);
    if (v && v->type == LTV_INT) return v->i;
    if (v && v->type == LTV_BOOL) return v->i;
    return def;
}

int lane_toml_bool(const lane_toml *t, const char *table, const char *key, int def)
{
    const lane_toml_val *v = lane_toml_find_val(t, table, key);
    if (v && (v->type == LTV_BOOL || v->type == LTV_INT)) return v->i != 0;
    return def;
}

int lane_toml_arr_count(const lane_toml *t, const char *name)
{
    int count = 0;
    if (!t) return 0;
    char probe[512];
    for (int i = 0; i < 100000; i++) {
        snprintf(probe, sizeof probe, "%s.%d", name, i);
        if (!lane_toml_find(t, probe)) break;
        count++;
    }
    return count;
}

const char *lane_toml_arr_str(const lane_toml *t, const char *name, int idx, const char *key, const char *def)
{
    char full[512];
    snprintf(full, sizeof full, "%s.%d", name, idx);
    return lane_toml_str(t, full, key, def);
}

long lane_toml_arr_int(const lane_toml *t, const char *name, int idx, const char *key, long def)
{
    char full[512];
    snprintf(full, sizeof full, "%s.%d", name, idx);
    return lane_toml_int(t, full, key, def);
}

int lane_toml_arr_bool(const lane_toml *t, const char *name, int idx, const char *key, int def)
{
    char full[512];
    snprintf(full, sizeof full, "%s.%d", name, idx);
    return lane_toml_bool(t, full, key, def);
}

int lane_toml_table_count(const lane_toml *t)
{
    return t ? t->n : 0;
}

const char *lane_toml_table_name(const lane_toml *t, int i)
{
    if (!t || i < 0 || i >= t->n) return NULL;
    return t->tables[i].name;
}

int lane_toml_val_count(const lane_toml *t, const char *table)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    return tb ? tb->n : 0;
}

const char *lane_toml_val_key(const lane_toml *t, const char *table, int i)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    if (!tb || i < 0 || i >= tb->n) return NULL;
    return tb->vals[i].key;
}

int lane_toml_val_type(const lane_toml *t, const char *table, int i)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    if (!tb || i < 0 || i >= tb->n) return -1;
    return (int)tb->vals[i].type;
}

const char *lane_toml_val_str(const lane_toml *t, const char *table, int i)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    if (!tb || i < 0 || i >= tb->n) return NULL;
    return tb->vals[i].s;
}

long lane_toml_val_int(const lane_toml *t, const char *table, int i)
{
    const lane_toml_table *tb = lane_toml_find(t, table);
    if (!tb || i < 0 || i >= tb->n) return 0;
    return tb->vals[i].i;
}

static lane_toml_table *lane_toml_table_find(lane_toml *t, const char *name,
                                             int create)
{
    for (int i = 0; i < t->n; i++)
        if (!strcmp(t->tables[i].name, name)) return &t->tables[i];
    if (!create) return NULL;
    int idx = t->n;
    if (!lane_toml_table_new(t, name)) return NULL;
    return &t->tables[idx];
}

int lane_toml_set_str(lane_toml *t, const char *table, const char *key,
                      const char *val)
{
    if (!t || !table || !key || !val) return -1;
    lane_toml_table *tb = lane_toml_table_find(t, table, 1);
    if (!tb) return -1;
    lane_toml_val *v = lane_toml_val_new(tb, key);
    if (!v) return -1;
    char *ns = strdup(val);
    if (!ns) return -1;
    free(v->s);
    v->s = ns;
    v->type = LTV_STR;
    return 0;
}

int lane_toml_set_int(lane_toml *t, const char *table, const char *key,
                      long val)
{
    if (!t || !table || !key) return -1;
    lane_toml_table *tb = lane_toml_table_find(t, table, 1);
    if (!tb) return -1;
    lane_toml_val *v = lane_toml_val_new(tb, key);
    if (!v) return -1;
    free(v->s);
    v->s = NULL;
    v->i = val;
    v->type = LTV_INT;
    return 0;
}
