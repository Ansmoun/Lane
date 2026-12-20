#include "lane/laned.h"
#include "lane/log.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static const char *CONF_BASE =
    "[palette]\nbg = \"#0a0c10\"\n"
    "[[modules]]\nname = \"bar\"\ncmd = \"sleep 997\"\nrespawn = true\n"
    "[[modules]]\nname = \"wm\"\ncmd = \"sleep 998\"\nrespawn = true\n";

static const char *CONF_WM_CHANGED =
    "[palette]\nbg = \"#101216\"\n"
    "[[modules]]\nname = \"bar\"\ncmd = \"sleep 997\"\nrespawn = true\n"
    "[[modules]]\nname = \"wm\"\ncmd = \"sleep 999\"\nrespawn = true\n";

static const char *CONF_WM_GONE =
    "[palette]\nbg = \"#101216\"\n"
    "[[modules]]\nname = \"bar\"\ncmd = \"sleep 997\"\nrespawn = true\n";

static const char *CONF_WM_ADDED =
    "[palette]\nbg = \"#101216\"\n"
    "[[modules]]\nname = \"bar\"\ncmd = \"sleep 997\"\nrespawn = true\n"
    "[[modules]]\nname = \"wm\"\ncmd = \"sleep 995\"\nrespawn = true\n"
    "[[modules]]\nname = \"extra\"\ncmd = \"sleep 994\"\nrespawn = true\n";

int main(void)
{
    lane_supervisor *sv = lane_supervisor_new();
    CHECK(sv != NULL);

    lane_conf cf;
    CHECK(lane_conf_load_text(&cf, CONF_BASE) == 0);
    CHECK(laned_apply_conf(sv, &cf) == 2);
    CHECK(lane_supervisor_alive(sv, "bar") == 1);
    CHECK(lane_supervisor_alive(sv, "wm") == 1);
    pid_t pid_wm = lane_supervisor_pid(sv, "wm");
    CHECK(pid_wm > 0);
    lane_conf_free(&cf);

    usleep(60000);

    CHECK(lane_conf_load_text(&cf, CONF_WM_CHANGED) == 0);
    CHECK(laned_apply_conf(sv, &cf) == 1);
    CHECK(lane_supervisor_alive(sv, "wm") == 1);
    pid_t pid_wm2 = lane_supervisor_pid(sv, "wm");
    CHECK(pid_wm2 > 0 && pid_wm2 != pid_wm);
    lane_conf_free(&cf);

    usleep(60000);

    CHECK(lane_conf_load_text(&cf, CONF_WM_GONE) == 0);
    CHECK(laned_apply_conf(sv, &cf) == 1);
    CHECK(lane_supervisor_alive(sv, "wm") == 0);
    CHECK(lane_supervisor_alive(sv, "bar") == 1);
    lane_conf_free(&cf);

    usleep(60000);

    CHECK(lane_conf_load_text(&cf, CONF_WM_ADDED) == 0);
    CHECK(laned_apply_conf(sv, &cf) == 2);
    CHECK(lane_supervisor_alive(sv, "wm") == 1);
    CHECK(lane_supervisor_alive(sv, "extra") == 1);
    lane_conf_free(&cf);

    setenv("LANE_WM", "sleep 996", 1);
    CHECK(lane_conf_load_text(&cf, CONF_BASE) == 0);
    (void)laned_apply_conf(sv, &cf);
    CHECK(strcmp(lane_conf_module_cmd(&cf, 1), "sleep 996") == 0);
    lane_conf_free(&cf);
    unsetenv("LANE_WM");

    lane_supervisor_stop_all(sv);
    for (int i = 0; i < 50; i++) {
        lane_supervisor_reap(sv, -1);
        if (lane_supervisor_count_alive(sv) == 0) break;
        usleep(20000);
    }
    CHECK(lane_supervisor_count_alive(sv) == 0);
    lane_supervisor_free(sv);

    if (n_fail) {
        fprintf(stderr, "test_reload: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_reload TODO OK (WM cambiado en caliente: pid %d -> %d)\n",
           (int)pid_wm, (int)pid_wm2);
    return 0;
}
