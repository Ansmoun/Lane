#include "lane/sampler.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void lane_sampler_path(const lane_sampler_env *env, char *buf, size_t cap, const char *fmt, const char *a)
{
    int off = snprintf(buf, cap, "%s/", env && env->root ? env->root : "");
    if (off < 0 || (size_t)off >= cap) return;
    snprintf(buf + off, cap - (size_t)off, fmt, a);
}

static int lane_read_trimmed(const char *path, char *out, size_t cap)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(out, (int)cap, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    size_t n = strlen(out);
    while (n && (out[n - 1] == '\n' || out[n - 1] == ' ')) out[--n] = '\0';
    return 0;
}

static int lane_find_battery(const lane_sampler_env *env, char *name, size_t cap)
{
    char base[256];
    snprintf(base, sizeof base, "%ssys/class/power_supply",
             env && env->root ? env->root : "");
    DIR *d = opendir(base);
    if (!d) return -1;
    int found = -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "BAT", 3) == 0) {
            snprintf(name, cap, "%s", e->d_name);
            found = 0;
            break;
        }
    }
    closedir(d);
    return found;
}

int lane_sampler_battery(const lane_sampler_env *env, lane_strbuf *out, const char *accent)
{
    char bat[256];
    if (lane_find_battery(env, bat, sizeof bat) != 0) {
        if (lane_sb_add(out, "", 0)) return -1;
        return 0;
    }
    char path[512], line[128];
    lane_sampler_path(env, path, sizeof path, "sys/class/power_supply/%s/capacity", bat);
    if (lane_read_trimmed(path, line, sizeof line) != 0) return -1;
    long cap = strtol(line, NULL, 10);

    char status[64] = "?";
    lane_sampler_path(env, path, sizeof path, "sys/class/power_supply/%s/status", bat);
    lane_read_trimmed(path, status, sizeof status);
    const char *icon = strstr(status, "Charg") ? "+" : "";
    return lane_sb_addf(out, "<span foreground=\"%s\">%s%ld%%</span>", accent, icon, cap);
}

int lane_sampler_cpu(const lane_sampler_env *env, lane_strbuf *out, const char *accent, long *state)
{
    char path[512];
    lane_sampler_path(env, path, sizeof path, "proc/stat", NULL);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[256];
    if (!fgets(line, sizeof line, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);

    long long user = 0, nice = 0, sys = 0, idle = 0, iow = 0;
    if (sscanf(line, "cpu %lld %lld %lld %lld %lld", &user, &nice, &sys, &idle, &iow) < 4) return -1;

    long long total = user + nice + sys + idle + iow;
    long long busy = total - idle - iow;
    long long pt = state[0], pb = state[1];
    state[0] = total;
    state[1] = busy;

    int pct = -1;
    if (pt > 0 && total > pt)
        pct = (int)((busy - pb) * 100 / (total - pt));

    if (pct < 0)
        return lane_sb_addf(out, "<span foreground=\"%s\">cpu --</span>", accent);
    return lane_sb_addf(out, "<span foreground=\"%s\">cpu %d%%</span>", accent, pct);
}

int lane_sampler_mem(const lane_sampler_env *env, lane_strbuf *out, const char *accent)
{
    char path[512];
    lane_sampler_path(env, path, sizeof path, "proc/meminfo", NULL);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[256];
    long total = 0, avail = 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "MemTotal: %ld kB", &total) == 1) continue;
        if (sscanf(line, "MemAvailable: %ld kB", &avail) == 1) continue;
        if (total && avail) break;
    }
    fclose(f);
    if (!total) return -1;
    int pct = (int)((total - avail) * 100 / total);
    return lane_sb_addf(out, "<span foreground=\"%s\">mem %d%%</span>", accent, pct);
}

int lane_sampler_net(const lane_sampler_env *env, lane_strbuf *out, const char *accent, long long *state)
{
    char path[512];
    lane_sampler_path(env, path, sizeof path, "proc/net/dev", NULL);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[512];
    long long rx = 0, tx = 0;
    while (fgets(line, sizeof line, f)) {
        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = ' ';
        char ifname[64];
        long long rxb = 0, txb = 0;
        if (sscanf(line, "%63s %lld %*s %*s %*s %*s %*s %*s %*s %lld", ifname, &rxb, &txb) < 3) continue;
        if (!strcmp(ifname, "lo")) continue;
        rx += rxb;
        tx += txb;
    }
    fclose(f);

    char rxs[32], txs[32];
    if (rx > 1 << 20) snprintf(rxs, sizeof rxs, "%.1fM", rx / 1048576.0);
    else snprintf(rxs, sizeof rxs, "%.0fK", rx / 1024.0);
    if (tx > 1 << 20) snprintf(txs, sizeof txs, "%.1fM", tx / 1048576.0);
    else snprintf(txs, sizeof txs, "%.0fK", tx / 1024.0);

    (void)state;
    return lane_sb_addf(out, "<span foreground=\"%s\">%s/%s</span>", accent, rxs, txs);
}
