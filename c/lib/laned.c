#include "lane/laned.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "lane/conf.h"
#include "lane/log.h"
#include "lane/supervise.h"

static volatile sig_atomic_t g_stop = 0;
static volatile sig_atomic_t g_sigchld = 0;
static volatile sig_atomic_t g_reload = 0;

static void apply_wm_override(lane_conf *cf)
{
    const char *wm = getenv("LANE_WM");
    if (!wm || !*wm) return;
    const char *cmd = !strcmp(wm, "ninguno") ? "" : wm;
    int found = -1;
    for (int i = 0; i < lane_conf_module_count(cf); i++) {
        const char *name = lane_conf_module_name(cf, i);
        if (name && !strcmp(name, "wm")) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        (void)lane_conf_set_module_cmd(cf, found, cmd);
    } else if (*cmd) {
        (void)lane_conf_add_module(cf, "wm", cmd, 1);
    }
}

static void on_term(int sig)
{
    (void)sig;
    g_stop = 1;
}

static void on_chld(int sig)
{
    (void)sig;
    g_sigchld = 1;
}

static void on_hup(int sig)
{
    (void)sig;
    g_reload = 1;
}

int laned_apply_conf(lane_supervisor *sv, lane_conf *cf)
{
    if (!sv || !cf) return -1;
    apply_wm_override(cf);
    int changes = 0;

    for (int i = 0; i < lane_conf_module_count(cf); i++) {
        const char *name = lane_conf_module_name(cf, i);
        const char *cmd = lane_conf_module_cmd(cf, i);
        if (!name || !*name || !cmd || !*cmd) continue;
        int cur = lane_supervisor_alive(sv, name);
        if (cur < 0) {
            if (lane_supervisor_add(sv, name, cmd,
                                    lane_conf_module_respawn(cf, i)) == 0 &&
                lane_supervisor_start_one(sv, name) == 0) {
                LANE_LOGI("laned", "reload: módulo %s agregado", name);
                changes++;
            }
            continue;
        }
        int r = lane_supervisor_set_cmd(sv, name, cmd,
                                        lane_conf_module_respawn(cf, i));
        if (r > 0) {
            LANE_LOGI("laned", "reload: módulo %s reiniciado (cmd nuevo)", name);
            changes++;
        }
    }

    for (int i = lane_supervisor_count(sv) - 1; i >= 0; i--) {
        const char *name = lane_supervisor_name(sv, i);
        if (!name || !*name) continue;
        int found = 0;
        for (int j = 0; j < lane_conf_module_count(cf); j++) {
            const char *mname = lane_conf_module_name(cf, j);
            if (mname && !strcmp(mname, name)) { found = 1; break; }
        }
        if (!found) {
            LANE_LOGI("laned", "reload: módulo %s quitado", name);
            lane_supervisor_remove(sv, name);
            changes++;
        }
    }

    return changes;
}

int laned_run(const char *conf_path, int volatile *stop)
{
    lane_conf cf;
    if (lane_conf_load(&cf, conf_path) != 0) {
        LANE_LOGE("laned", "no pude leer config %s", conf_path);
        return 1;
    }
    apply_wm_override(&cf);

    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);
    signal(SIGCHLD, on_chld);
    signal(SIGHUP, on_hup);

    lane_supervisor *sv = lane_supervisor_new();
    if (!sv) return 1;

    int n = lane_conf_module_count(&cf);
    int added = 0;
    for (int i = 0; i < n; i++) {
        const char *cmd = lane_conf_module_cmd(&cf, i);
        if (!cmd || !*cmd) {
            LANE_LOGW("laned", "módulo %d sin cmd, omitido", i);
            continue;
        }
        if (lane_supervisor_add(sv, lane_conf_module_name(&cf, i), cmd,
                                lane_conf_module_respawn(&cf, i)) == 0)
            added++;
        else
            LANE_LOGE("laned", "no pude registrar módulo %s", lane_conf_module_name(&cf, i));
    }
    lane_conf_free(&cf);

    LANE_LOGI("laned", "iniciando %d módulos", added);
    lane_supervisor_start(sv);

    while (!g_stop && !(stop && *stop)) {
        lane_supervisor_reap(sv, -1);
        lane_supervisor_due(sv, -1);
        if (g_reload) {
            g_reload = 0;
            lane_conf ncf;
            if (lane_conf_load(&ncf, conf_path) == 0) {
                int ch = laned_apply_conf(sv, &ncf);
                lane_conf_free(&ncf);
                LANE_LOGI("laned", "reload: %d cambios aplicados", ch);
            } else {
                LANE_LOGE("laned", "reload: config inválida, sigo con la actual");
            }
        }
        struct timespec ts = { 0, 200 * 1000 * 1000 };
        nanosleep(&ts, NULL);
    }

    LANE_LOGI("laned", "corte: señalando TERM a los módulos");
    lane_supervisor_stop_all(sv);
    for (int i = 0; i < 20; i++) {
        if (lane_supervisor_reap(sv, -1) == 0 && lane_supervisor_count_alive(sv) == 0) break;
        struct timespec ts = { 0, 100 * 1000 * 1000 };
        nanosleep(&ts, NULL);
    }
    lane_supervisor_free(sv);
    LANE_LOGI("laned", "salida limpia");
    return 0;
}
