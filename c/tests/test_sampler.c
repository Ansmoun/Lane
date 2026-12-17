#include "lane/sampler.h"
#include "lane/strbuf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static void mkdir_p(const char *p)
{
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s", p);
    for (char *c = tmp + 1; *c; c++) {
        if (*c == '/') {
            *c = '\0';
            mkdir(tmp, 0755);
            *c = '/';
        }
    }
    mkdir(tmp, 0755);
}

static void write_file(const char *path, const char *content)
{
    FILE *f = fopen(path, "w");
    if (!f) {
        fprintf(stderr, "FALLA: no pude escribir %s\n", path);
        n_fail++;
        return;
    }
    fputs(content, f);
    fclose(f);
}

int main(void)
{
    (void)!system("rm -rf /tmp/lane-sampler-test");
    mkdir_p("/tmp/lane-sampler-test/proc");
    mkdir_p("/tmp/lane-sampler-test/proc/net");
    mkdir_p("/tmp/lane-sampler-test/sys/class/power_supply/BAT0");
    write_file("/tmp/lane-sampler-test/sys/class/power_supply/BAT0/capacity", "85\n");
    write_file("/tmp/lane-sampler-test/sys/class/power_supply/BAT0/status", "Discharging\n");
    write_file("/tmp/lane-sampler-test/proc/stat",
               "cpu  100 0 50 850 0 0 0 0 0 0\n");
    write_file("/tmp/lane-sampler-test/proc/meminfo",
               "MemTotal:       16000000 kB\n"
               "MemFree:         4000000 kB\n"
               "MemAvailable:    8000000 kB\n");
    write_file("/tmp/lane-sampler-test/proc/net/dev",
               "Inter-|   Receive                                                |  Transmit\n"
               " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
               "    lo: 1000000    1000    0    0    0     0          0         0  1000000    1000    0    0    0     0       0          0\n"
               "  eth0: 2097152    2000    0    0    0     0          0         0   524288    1500    0    0    0     0       0          0\n");

    lane_sampler_env env = { .root = "/tmp/lane-sampler-test/" };
    lane_strbuf out;
    CHECK(lane_sb_init(&out) == 0);

    CHECK(lane_sampler_battery(&env, &out, "#ff9900") == 0);
    CHECK(strstr(lane_sb_cstr(&out), "85%") != NULL);
    CHECK(strstr(lane_sb_cstr(&out), "#ff9900") != NULL);
    lane_sb_reset(&out);

    long cpu_state[2] = { 0, 0 };
    CHECK(lane_sampler_cpu(&env, &out, "#ff9900", cpu_state) == 0);
    CHECK(strstr(lane_sb_cstr(&out), "cpu --") != NULL);
    lane_sb_reset(&out);

    write_file("/tmp/lane-sampler-test/proc/stat", "cpu  105 0 50 895 0 0 0 0 0 0\n");
    CHECK(lane_sampler_cpu(&env, &out, "#ff9900", cpu_state) == 0);
    CHECK(strstr(lane_sb_cstr(&out), "cpu 10%") != NULL);
    lane_sb_reset(&out);

    CHECK(lane_sampler_mem(&env, &out, "#ff9900") == 0);
    CHECK(strstr(lane_sb_cstr(&out), "mem 50%") != NULL);
    lane_sb_reset(&out);

    CHECK(lane_sampler_net(&env, &out, "#ff9900", NULL) == 0);
    CHECK(strstr(lane_sb_cstr(&out), "2.0M/512K") != NULL);
    lane_sb_reset(&out);

    lane_sampler_env none = { .root = "/tmp/lane-sampler-nada/" };
    CHECK(lane_sampler_battery(&none, &out, "#ff9900") == 0);
    CHECK(out.len == 0);
    CHECK(lane_sampler_mem(&none, &out, "#ff9900") == -1);
    CHECK(lane_sampler_cpu(&none, &out, "#ff9900", cpu_state) == -1);
    lane_sb_free(&out);

    if (n_fail) {
        fprintf(stderr, "test_sampler: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_sampler: TODO OK\n");
    return 0;
}
