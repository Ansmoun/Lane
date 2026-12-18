/* lane/powerd — núcleo del daemon de energía (B3). */

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "lane/powerd.h"

#define LOGIN1 "org.freedesktop.login1"
#define LOGIN1_PATH "/org/freedesktop/login1"
#define LOGIN1_MGR "org.freedesktop.login1.Manager"

static int read_int_file(const char *path, int *out)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int v = -1;
    if (fscanf(f, "%d", &v) != 1) {
        fclose(f);
        return -1;
    }
    fclose(f);
    *out = v;
    return 0;
}

static int read_line_file(const char *path, char *out, size_t n)
{
    if (!out || n == 0) return -1;
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    out[0] = 0;
    if (!fgets(out, (int)n, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    size_t l = strlen(out);
    while (l > 0 && (out[l - 1] == '\n' || out[l - 1] == ' '))
        out[--l] = 0;
    return 0;
}

int lane_powerd_battery(const char *dir, int *pct, int *charging)
{
    if (!dir) dir = "/sys/class/power_supply";
    DIR *d = opendir(dir);
    if (!d) return -1;
    int found = -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (strncmp(e->d_name, "BAT", 3) != 0) continue;
        char path[512];
        snprintf(path, sizeof path, "%s/%s/capacity", dir, e->d_name);
        int v;
        if (read_int_file(path, &v) == 0) {
            found = v;
            if (charging) {
                snprintf(path, sizeof path, "%s/%s/status", dir, e->d_name);
                char st[64];
                *charging = read_line_file(path, st, sizeof st) == 0 &&
                            strstr(st, "Discharg") == NULL;
            }
            break;
        }
    }
    closedir(d);
    if (found >= 0 && pct) *pct = found;
    return found >= 0 ? 0 : -1;
}

int lane_powerd_lid_closed(const char *dir)
{
    if (!dir) dir = "/proc/acpi/button/lid";
    DIR *d = opendir(dir);
    if (!d) return 0;
    int closed = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char path[512];
        snprintf(path, sizeof path, "%s/%s/state", dir, e->d_name);
        char st[64];
        if (read_line_file(path, st, sizeof st) == 0 &&
            strstr(st, "closed")) {
            closed = 1;
            break;
        }
    }
    closedir(d);
    return closed;
}

/* Resuelve el directorio del dispositivo: si name es NULL, dir puede ser
 * la clase (subdirs) o ya el dispositivo (tiene max_brightness). */
static int resolve_dev(const char *dir, const char *name, char *dev,
                       size_t devn, char *devname, size_t namen)
{
    char probe[512];
    if (!name) {
        snprintf(probe, sizeof probe, "%.496s/max_brightness", dir);
        struct stat st;
        if (stat(probe, &st) == 0) {
            const char *base = strrchr(dir, '/');
            snprintf(devname, namen, "%.63s", base ? base + 1 : dir);
            snprintf(dev, devn, "%s", dir);
            return 0;
        }
        DIR *d = opendir(dir);
        if (!d) return -1;
        int ok = -1;
        struct dirent *e;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.') continue;
            snprintf(dev, devn, "%s/%s", dir, e->d_name);
            snprintf(devname, namen, "%.63s", e->d_name);
            ok = 0;
            break;
        }
        closedir(d);
        return ok;
    }
    snprintf(dev, devn, "%s/%s", dir, name);
    snprintf(devname, namen, "%.63s", name);
    return 0;
}

int lane_powerd_brightness_get(const char *dir, const char *name, int *pct)
{
    if (!dir) dir = "/sys/class/backlight";
    char dev[512], devname[64];
    if (resolve_dev(dir, name, dev, sizeof dev, devname,
                    sizeof devname) != 0)
        return -1;
    char path[512];
    int cur, max;
    snprintf(path, sizeof path, "%.496s/brightness", dev);
    if (read_int_file(path, &cur) != 0) return -1;
    snprintf(path, sizeof path, "%.496s/max_brightness", dev);
    if (read_int_file(path, &max) != 0 || max <= 0) return -1;
    if (pct) *pct = (int)((long long)cur * 100 / max);
    return 0;
}

int lane_powerd_brightness_set(lane_dbus *bus, const char *dir,
                               const char *name, int pct)
{
    if (!dir) dir = "/sys/class/backlight";
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    char dev[512], devname[64];
    if (resolve_dev(dir, name, dev, sizeof dev, devname,
                    sizeof devname) != 0)
        return -1;
    char path[512];
    int max;
    snprintf(path, sizeof path, "%.496s/max_brightness", dev);
    if (read_int_file(path, &max) != 0 || max <= 0) return -1;
    int val = (int)((long long)max * pct / 100);

    if (bus) {
        lane_dbus_value args[3] = {
            { .kind = LDB_STRING, .v.s = "backlight" },
            { .kind = LDB_STRING, .v.s = devname },
            { .kind = LDB_UINT32, .v.u = (uint32_t)val },
        };
        if (lane_dbus_call(bus, LOGIN1, LOGIN1_PATH, LOGIN1_MGR,
                           "SetBrightness", "ssu", args, NULL, 3000) == 0)
            return 0;
    }
    snprintf(path, sizeof path, "%.496s/brightness", dev);
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "%d\n", val);
    fclose(f);
    return 0;
}

static int login1_call(lane_dbus *bus, const char *member)
{
    if (!bus) return -1;
    return lane_dbus_call(bus, LOGIN1, LOGIN1_PATH, LOGIN1_MGR, member, "",
                          NULL, NULL, 3000);
}

int lane_powerd_suspend(lane_dbus *bus) { return login1_call(bus, "Suspend"); }

int lane_powerd_poweroff(lane_dbus *bus) { return login1_call(bus, "PowerOff"); }

int lane_powerd_reboot(lane_dbus *bus) { return login1_call(bus, "Reboot"); }

struct lane_powerd {
    lane_dbus *bus;
    lane_powerd_cfg cfg;
    int bat_pct;
    int charging;
    int low_fired;
    int lid_closed;
    int lid_fired;
};

lane_powerd *lane_powerd_new(lane_dbus *bus, const lane_powerd_cfg *cfg)
{
    lane_powerd *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->bus = bus;
    p->cfg = *cfg;
    if (!p->cfg.poll_ms) p->cfg.poll_ms = 2000;
    if (!p->cfg.low_pct) p->cfg.low_pct = 15;
    if (!p->cfg.low_action[0])
        snprintf(p->cfg.low_action, sizeof p->cfg.low_action, "suspend");
    if (!p->cfg.lid_action[0])
        snprintf(p->cfg.lid_action, sizeof p->cfg.lid_action, "suspend");
    return p;
}

void lane_powerd_free(lane_powerd *p) { free(p); }

int lane_powerd_tick(lane_powerd *p, unsigned *out_flags)
{
    if (!p) return -1;
    unsigned flags = 0;
    int pct = 0, charging = 0;
    if (lane_powerd_battery(p->cfg.power_supply_dir, &pct, &charging) == 0) {
        p->bat_pct = pct;
        p->charging = charging;
        if (!charging && pct <= p->cfg.low_pct && !p->low_fired) {
            if (!strcmp(p->cfg.low_action, "suspend") &&
                lane_powerd_suspend(p->bus) == 0)
                flags |= LANE_POWERD_F_SUSPEND;
            p->low_fired = 1;
            flags |= LANE_POWERD_F_BATTERY;
        } else if (charging || pct > p->cfg.low_pct) {
            p->low_fired = 0;
        }
    }
    int lid = lane_powerd_lid_closed(p->cfg.lid_dir);
    if (lid && !p->lid_closed && !p->lid_fired) {
        if (!strcmp(p->cfg.lid_action, "suspend") &&
            lane_powerd_suspend(p->bus) == 0)
            flags |= LANE_POWERD_F_SUSPEND;
        p->lid_fired = 1;
        flags |= LANE_POWERD_F_LID;
    } else if (!lid) {
        p->lid_fired = 0;
    }
    p->lid_closed = lid;
    if (out_flags) *out_flags = flags;
    return 0;
}

int lane_powerd_drain(lane_powerd *p, int timeout_ms, int *sleeping)
{
    if (!p || !p->bus) return 0;
    lane_dbus_msg m;
    int r = lane_dbus_next_msg(p->bus, &m, timeout_ms);
    if (r <= 0) return r;
    if (sleeping) *sleeping = 0;
    if (m.type == 4 && !strcmp(m.member, "PrepareForSleep") &&
        m.nargs > 0 && m.args[0].kind == LDB_BOOL && sleeping)
        *sleeping = m.args[0].v.b ? 1 : 0;
    return 1;
}
