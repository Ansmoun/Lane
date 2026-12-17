#include "lane/control.h"
#include "lane/log.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

const lane_palette_preset LANE_PALETTES[] = {
    { "#0a0c10", "#e6e6e6", "#6b9ede", "void dark" },
    { "#101216", "#dddddd", "#6aa84f", "bosque" },
    { "#1a1b26", "#c0caf5", "#7aa2f7", "tokyo" },
    { "#fdf6e3", "#657b83", "#b58900", "solar claro" },
    { "#282828", "#ebdbb2", "#fe8019", "gruv" },
};
const int LANE_NPALETTES = 5;

const char *LANE_FONTS[] = {
    "Noto Sans 11",
    "DejaVu Sans 11",
    "DejaVu Sans 10",
    "Noto Sans Mono 11",
    "Ubuntu 11",
};
const int LANE_NFONTS = 5;

const char *LANE_WMS[] = { "ninguno", "icewm", "bspwm", "openbox" };
const int LANE_NWMS = 4;

static const char *lane_control_pick_path(char *out, size_t cap,
                                          const char *conf_path)
{
    if (conf_path && *conf_path) {
        snprintf(out, cap, "%s", conf_path);
        return out;
    }
    if (access("/etc/lane/lane.toml", R_OK) == 0) {
        snprintf(out, cap, "/etc/lane/lane.toml");
        return out;
    }
    snprintf(out, cap, "%s/.config/lane/lane.toml", getenv("HOME") ?: "");
    return out;
}

int lane_control_open(lane_control *c, const char *conf_path,
                      const char *gen_dir)
{
    memset(c, 0, sizeof *c);
    lane_control_pick_path(c->path, sizeof c->path, conf_path);
    snprintf(c->gen_dir, sizeof c->gen_dir, "%s",
             gen_dir && *gen_dir ? gen_dir : "/tmp");
    if (lane_conf_load(&c->cf, c->path) != 0) {
        LANE_LOGE("lane-control", "no pude leer %s", c->path);
        return -1;
    }

    const char *bg = lane_conf_str(&c->cf, "palette", "bg", "");
    for (int i = 0; i < LANE_NPALETTES; i++) {
        if (!strcmp(LANE_PALETTES[i].bg, bg)) { c->pal_idx = i; break; }
    }
    const char *font = lane_conf_str(&c->cf, "palette", "font", "");
    for (int i = 0; i < LANE_NFONTS; i++) {
        if (!strcmp(LANE_FONTS[i], font)) { c->font_idx = i; break; }
    }
    for (int i = 0; i < lane_conf_module_count(&c->cf); i++) {
        const char *n = lane_conf_module_name(&c->cf, i);
        if (n && !strcmp(n, "wm")) {
            const char *cmd = lane_conf_module_cmd(&c->cf, i) ?: "";
            for (int w = 1; w < LANE_NWMS; w++) {
                if (!strcmp(LANE_WMS[w], cmd)) { c->wm_idx = w; break; }
            }
            if (c->wm_idx == 0 && *cmd) c->wm_idx = -1;
            break;
        }
    }
    return 0;
}

void lane_control_cycle_palette(lane_control *c, int dir)
{
    c->pal_idx = (c->pal_idx + dir + LANE_NPALETTES) % LANE_NPALETTES;
    const lane_palette_preset *p = &LANE_PALETTES[c->pal_idx];
    lane_conf_set_str(&c->cf, "palette", "bg", p->bg);
    lane_conf_set_str(&c->cf, "palette", "fg", p->fg);
    lane_conf_set_str(&c->cf, "palette", "accent", p->accent);
}

void lane_control_cycle_font(lane_control *c, int dir)
{
    c->font_idx = (c->font_idx + dir + LANE_NFONTS) % LANE_NFONTS;
    lane_conf_set_str(&c->cf, "palette", "font", LANE_FONTS[c->font_idx]);
}

void lane_control_cycle_wm(lane_control *c, int dir)
{
    c->wm_idx = (c->wm_idx + dir + LANE_NWMS) % LANE_NWMS;
}

static void lane_control_sync_wm(lane_control *c)
{
    const char *wm = LANE_WMS[c->wm_idx];

    int found = -1;
    for (int i = 0; i < lane_conf_module_count(&c->cf); i++) {
        const char *n = lane_conf_module_name(&c->cf, i);
        if (n && !strcmp(n, "wm")) { found = i; break; }
    }

    if (!strcmp(wm, "ninguno")) {
        if (found >= 0)
            lane_conf_set_module_cmd(&c->cf, found, "");
        return;
    }
    if (found < 0)
        lane_conf_add_module(&c->cf, "wm", wm, 1);
    else
        lane_conf_set_module_cmd(&c->cf, found, wm);
}

int lane_control_save(lane_control *c)
{
    lane_control_sync_wm(c);
    lane_strbuf out = {0};
    if (lane_sb_init(&out) != 0) return -1;
    if (lane_conf_write_text(&c->cf, &out) != 0) {
        lane_sb_free(&out);
        return -1;
    }
    FILE *f = fopen(c->path, "wb");
    if (!f) {
        lane_sb_free(&out);
        return -1;
    }
    size_t len = out.len;
    int ok = fwrite(lane_sb_cstr(&out), 1, len, f) == len;
    fclose(f);
    lane_sb_free(&out);
    return ok ? 0 : -1;
}

int lane_control_apply(lane_control *c)
{
    if (lane_control_save(c) != 0) return -1;

    char gen[1100];
    pid_t pid = fork();
    if (pid == 0) {
        execl("/opt/lane/bin/lane-gen", "lane-gen", c->path, "all",
              c->gen_dir, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) {
        int st;
        waitpid(pid, &st, 0);
        if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0))
            LANE_LOGW("lane-control", "lane-gen falló (revisá el PATH)");
    }

    pid_t laned = 0;
    FILE *pf = fopen("/tmp/laned.pid", "r");
    if (pf) {
        if (fscanf(pf, "%d", &laned) != 1) laned = 0;
        fclose(pf);
    }
    if (laned > 1) {
        kill((pid_t)laned, SIGHUP);
        LANE_LOGI("lane-control", "SIGHUP a laned (pid %d)", (int)laned);
        snprintf(gen, sizeof gen, "%s", "aplicado");
        return 0;
    }
    LANE_LOGW("lane-control", "no encontré /tmp/laned.pid; config guardada");
    return 0;
}

void lane_control_close(lane_control *c)
{
    lane_conf_free(&c->cf);
}
