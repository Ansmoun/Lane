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

int laned_run(const char *conf_path, int volatile *stop)
{
    lane_conf cf;
    if (lane_conf_load(&cf, conf_path) != 0) {
        LANE_LOGE("laned", "no pude leer config %s", conf_path);
        return 1;
    }

    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);
    signal(SIGCHLD, on_chld);
    signal(SIGHUP, SIG_IGN);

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
