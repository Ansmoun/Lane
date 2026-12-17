#include "lane/supervise.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void msleep(long ms)
{
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000 };
    nanosleep(&ts, NULL);
}

int main(void)
{
    signal(SIGCHLD, SIG_DFL);
    lane_supervisor *sv = lane_supervisor_new();
    CHECK(sv != NULL);

    CHECK(lane_supervisor_add(sv, "duerme", "sleep 0.3", 0) == 0);
    CHECK(lane_supervisor_add(sv, "muere", "exit 1", 1) == 0);
    CHECK(lane_supervisor_add(sv, "vacio", "", 1) == -1);
    CHECK(lane_supervisor_add(sv, NULL, "x", 1) == -1);

    CHECK(lane_supervisor_start(sv) == 2);
    CHECK(lane_supervisor_alive(sv, "duerme") == 1);
    CHECK(lane_supervisor_alive(sv, "muere") == 1);
    CHECK(lane_supervisor_alive(sv, "noexiste") == -1);

    long t0 = now_ms();
    int saw_alive = 0;
    while (now_ms() - t0 < 1700) {
        lane_supervisor_reap(sv, -1);
        lane_supervisor_due(sv, -1);
        if (lane_supervisor_alive(sv, "muere") == 1) saw_alive = 1;
        msleep(20);
    }
    CHECK(lane_supervisor_alive(sv, "duerme") == 0);
    CHECK(saw_alive == 1);

    lane_supervisor_stop_all(sv);
    t0 = now_ms();
    while (now_ms() - t0 < 1000) {
        if (lane_supervisor_reap(sv, -1) == 0) break;
        msleep(50);
    }
    CHECK(lane_supervisor_alive(sv, "muere") == 0);

    lane_supervisor_free(sv);

    if (n_fail) {
        fprintf(stderr, "test_supervise: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_supervise: TODO OK\n");
    return 0;
}
