#include "lane/log.h"
#include "lane/supervise.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop = 0;
static void on_term(int sig) { (void)sig; g_stop = 1; }

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

int main(int argc, char **argv)
{
    long dur_ms = argc > 1 ? atol(argv[1]) : 3000;
    if (dur_ms < 500) dur_ms = 500;

    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);

    lane_supervisor *sv = lane_supervisor_new();
    if (!sv) return 1;

    if (lane_supervisor_add(sv, "flaky",
                            "sh -c 'sleep 0.2; exit 1'", 1) != 0) {
        lane_supervisor_free(sv);
        return 1;
    }
    if (lane_supervisor_add(sv, "stable", "sleep 1000", 1) != 0) {
        lane_supervisor_free(sv);
        return 1;
    }

    lane_supervisor_start(sv);
    long t0 = now_ms();
    int flaky_ends = 0;
    while (!g_stop && now_ms() - t0 < dur_ms) {
        if (lane_supervisor_reap(sv, -1) > 0) flaky_ends++;
        lane_supervisor_due(sv, now_ms());
        usleep(20000);
    }

    int ok = 1;
    if (flaky_ends < (int)(dur_ms / 1200)) {
        LANE_LOGE("soak", "respawn insuficiente: %d en %ld ms",
                  flaky_ends, dur_ms);
        ok = 0;
    }
    if (!lane_supervisor_alive(sv, "stable")) {
        LANE_LOGE("soak", "el módulo estable murió");
        ok = 0;
    }

    lane_supervisor_stop_all(sv);
    long t1 = now_ms();
    while (lane_supervisor_count_alive(sv) > 0 && now_ms() - t1 < 2000) {
        lane_supervisor_reap(sv, -1);
        usleep(10000);
    }
    if (lane_supervisor_count_alive(sv) != 0) {
        LANE_LOGE("soak", "quedaron hijos vivos tras SIGTERM ordenado");
        ok = 0;
    }
    lane_supervisor_free(sv);

    if (!ok) return 1;
    printf("soak TODO OK (%d respawns en %ld ms, apagado ordenado)\n",
           flaky_ends, dur_ms);
    return 0;
}
