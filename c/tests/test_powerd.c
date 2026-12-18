/* test_powerd — núcleo lane/powerd con fixtures y bus falso (elogind falso). */

#include "../lib/dbus.c"

#include <libgen.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "lane/powerd.h"

static int g_fail = 0, g_n = 0;

#define CHECK(cond) do { \
    g_n++; \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_fail++; \
    } else { \
        printf("%d ok\n", g_n); \
    } \
} while (0)

/* mismo bus falso que test_dbus (Suspend/SetBrightness con evidencia) */
static void srv_send(lane_dbus *srv, wbuf *w)
{
    size_t off = 0;
    while (off < w->len) {
        ssize_t r = write(srv->fd, w->p + off, w->len - off);
        if (r <= 0) {
            if (r < 0 && errno == EINTR) continue;
            break;
        }
        off += (size_t)r;
    }
    free(w->p);
}

static void srv_msg_common(lane_dbus *srv, wbuf *w, unsigned char type,
                           const lane_dbus_msg *m, const char *sig)
{
    wu8(w, 'l');
    wu8(w, type);
    wu8(w, 1);
    wu8(w, 1);
    wu32(w, 0);
    wu32(w, ++srv->serial);

    wbuf fields = {0};
    walign(&fields, 8);
    wu8(&fields, 5);
    wsig(&fields, "u");
    walign(&fields, 4);
    wu32(&fields, m->serial);
    if (type == 4) {
        walign(&fields, 8);
        wu8(&fields, 2);
        wsig(&fields, "s");
        wstring(&fields, "org.freedesktop.login1.Manager");
        walign(&fields, 8);
        wu8(&fields, 3);
        wsig(&fields, "s");
        wstring(&fields, "PrepareForSleep");
    } else if (m->sender[0]) {
        walign(&fields, 8);
        wu8(&fields, 6);
        wsig(&fields, "s");
        wstring(&fields, m->sender);
    }
    if (sig && *sig) {
        walign(&fields, 8);
        wu8(&fields, 8);
        wsig(&fields, "g");
        wsig(&fields, sig);
    }

    wu32(w, (uint32_t)fields.len);
    walign(w, 8);
    wput(w, fields.p, fields.len);
    free(fields.p);
    walign(w, 8);
}

static void srv_finish(lane_dbus *srv, wbuf *w, size_t body_off)
{
    uint32_t body_len = (uint32_t)(w->len - body_off);
    w->p[4] = (unsigned char)body_len;
    w->p[5] = (unsigned char)(body_len >> 8);
    w->p[6] = (unsigned char)(body_len >> 16);
    w->p[7] = (unsigned char)(body_len >> 24);
    srv_send(srv, w);
}

static void srv_reply(lane_dbus *srv, const lane_dbus_msg *m,
                      const char *sig, const char *sval)
{
    wbuf w = {0};
    srv_msg_common(srv, &w, 3, m, sig);
    size_t body_off = w.len;
    if (sig && (sig[0] == 's' || sig[0] == 'o')) {
        walign(&w, 4);
        wu32(&w, (uint32_t)strlen(sval));
        wput(&w, sval, strlen(sval) + 1);
    }
    srv_finish(srv, &w, body_off);
}

static void srv_signal_sleep(lane_dbus *srv, int entering)
{
    wbuf w = {0};
    lane_dbus_msg dummy;
    memset(&dummy, 0, sizeof dummy);
    srv_msg_common(srv, &w, 4, &dummy, "b");
    size_t body_off = w.len;
    walign(&w, 4);
    wu32(&w, (uint32_t)(entering ? 1 : 0));
    srv_finish(srv, &w, body_off);
}

static void fake_bus(const char *path, const char *result_file,
                     int ready_fd)
{
    alarm(20);
    int lfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (lfd < 0) _exit(3);
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    size_t n = strlen(path);
    if (n >= sizeof sa.sun_path) _exit(3);
    memcpy(sa.sun_path, path, n + 1);
    unlink(path);
    if (bind(lfd, (struct sockaddr *)&sa, sizeof sa) != 0) _exit(3);
    if (listen(lfd, 1) != 0) _exit(3);
    if (write(ready_fd, "r", 1) != 1) _exit(3);

    int cfd = accept(lfd, NULL, NULL);
    if (cfd < 0) _exit(3);

    char buf[128] = {0};
    size_t got = 0;
    while (got < sizeof buf - 1) {
        ssize_t r = read(cfd, buf + got, 1);
        if (r <= 0) _exit(3);
        if (buf[got] == '\n') break;
        got++;
    }
    if (write(cfd, "OK 0123456789abcdef\r\n", 21) != 21) _exit(3);
    got = 0;
    memset(buf, 0, sizeof buf);
    while (got < 7) {
        ssize_t r = read(cfd, buf + got, 7 - got);
        if (r <= 0) _exit(3);
        got += (size_t)r;
    }

    lane_dbus srv;
    memset(&srv, 0, sizeof srv);
    srv.fd = cfd;
    srv.rcap = 4096;
    srv.rbuf = malloc(srv.rcap);
    if (!srv.rbuf) _exit(3);

    for (;;) {
        if (srv.rlen < HDR_FIXED && rd_need(&srv, HDR_FIXED, 10000) != 0)
            _exit(0);
        size_t total = msg_total(srv.rbuf);
        if (rd_need(&srv, total, 10000) != 0) _exit(0);
        lane_dbus_msg m;
        if (parse_msg(&srv, &m) != 0) _exit(33);
        rd_consume(&srv, total);
        if (m.type != 1) continue;

        if (!strcmp(m.member, "Hello")) {
            srv_reply(&srv, &m, "s", ":1.0");
        } else if (!strcmp(m.member, "AddMatch")) {
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "Suspend")) {
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, "suspend\n");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "Reboot")) {
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, "reboot\n");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "PowerOff")) {
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, "poweroff\n");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "SetBrightness")) {
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, "set:%s/%s/%u\n",
                        m.nargs > 0 && m.args[0].kind == LDB_STRING
                            ? m.args[0].v.s : "?",
                        m.nargs > 1 && m.args[1].kind == LDB_STRING
                            ? m.args[1].v.s : "?",
                        m.nargs > 2 && m.args[2].kind == LDB_UINT32
                            ? m.args[2].v.u : 0u);
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "EmitWake")) {
            srv_reply(&srv, &m, NULL, NULL);
            srv_signal_sleep(&srv, 1);
        } else if (!strcmp(m.member, "EmitWake2")) {
            srv_reply(&srv, &m, NULL, NULL);
            srv_signal_sleep(&srv, 0);
        } else {
            srv_reply(&srv, &m, NULL, NULL);
        }
    }
}

static void wf(const char *path, const char *content)
{
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); exit(2); }
    fprintf(f, "%s", content);
    fclose(f);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    char dir[] = "/tmp/lane-powerd-test-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char sysdir[256], liddir[256], bkldir[256], batdir[256];
    snprintf(sysdir, sizeof sysdir, "%s/power_supply", dir);
    snprintf(batdir, sizeof batdir, "%s/power_supply/BAT0", dir);
    snprintf(liddir, sizeof liddir, "%s/button/lid", dir);
    snprintf(bkldir, sizeof bkldir, "%s/backlight/intel_backlight", dir);
    char pdir[256];
    snprintf(pdir, sizeof pdir, "%s/button", dir);
    if (mkdir(pdir, 0755) != 0) perror(pdir);
    snprintf(pdir, sizeof pdir, "%s/backlight", dir);
    if (mkdir(pdir, 0755) != 0) perror(pdir);
    if (mkdir(sysdir, 0755) != 0) perror(sysdir);
    if (mkdir(batdir, 0755) != 0) perror(batdir);
    if (mkdir(liddir, 0755) != 0) perror(liddir);
    snprintf(pdir, sizeof pdir, "%.250s/LID0", liddir);
    if (mkdir(pdir, 0755) != 0) perror(pdir);
    if (mkdir(bkldir, 0755) != 0) perror(bkldir);

    char cap[512], st[512], lidst[512], cur[512], max[512];
    snprintf(cap, sizeof cap, "%s/capacity", batdir);
    snprintf(st, sizeof st, "%s/status", batdir);
    snprintf(lidst, sizeof lidst, "%s/LID0/state", liddir);
    snprintf(cur, sizeof cur, "%s/brightness", bkldir);
    snprintf(max, sizeof max, "%s/max_brightness", bkldir);
    wf(cap, "73\n");
    wf(st, "Discharging\n");
    wf(lidst, "State:      open\n");
    wf(cur, "400\n");
    wf(max, "1000\n");

    /* bus falso */
    char buspath[256], result[256], addr[300];
    snprintf(buspath, sizeof buspath, "%s/bus", dir);
    snprintf(result, sizeof result, "%s/result", dir);
    snprintf(addr, sizeof addr, "unix:path=%s", buspath);
    int ready[2];
    if (pipe(ready) != 0) return 1;
    pid_t pid = fork();
    if (pid == 0) {
        close(ready[0]);
        fake_bus(buspath, result, ready[1]);
        _exit(0);
    }
    close(ready[1]);
    char rb;
    if (read(ready[0], &rb, 1) != 1) return 1;
    close(ready[0]);

    lane_dbus *bus = lane_dbus_connect(addr);
    CHECK(bus != NULL);
    if (!bus) {
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 1;
    }

    /* lecturas puras */
    int pct = 0, charging = 1;
    CHECK(lane_powerd_battery(sysdir, &pct, &charging) == 0);
    CHECK(pct == 73 && charging == 0);
    wf(st, "Charging\n");
    CHECK(lane_powerd_battery(sysdir, &pct, &charging) == 0);
    CHECK(charging == 1);
    CHECK(lane_powerd_lid_closed(liddir) == 0);
    wf(lidst, "State:      closed\n");
    CHECK(lane_powerd_lid_closed(liddir) == 1);
    wf(lidst, "State:      open\n");

    int bpct = 0;
    CHECK(lane_powerd_brightness_get(bkldir, NULL, &bpct) == 0);
    CHECK(bpct == 40);
    CHECK(lane_powerd_battery(NULL, NULL, NULL) == -1);

    /* brillo vía elogind */
    CHECK(lane_powerd_brightness_set(bus, bkldir, NULL, 80) == 0);

    /* núcleo: acción por batería baja (una vez) */
    lane_powerd_cfg cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.power_supply_dir = sysdir;
    cfg.lid_dir = liddir;
    cfg.low_pct = 15;
    snprintf(cfg.low_action, sizeof cfg.low_action, "suspend");
    snprintf(cfg.lid_action, sizeof cfg.lid_action, "suspend");
    lane_powerd *p = lane_powerd_new(bus, &cfg);
    CHECK(p != NULL);

    wf(cap, "8\n");
    wf(st, "Discharging\n");
    unsigned flags = 0;
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(flags & LANE_POWERD_F_BATTERY);
    CHECK(flags & LANE_POWERD_F_SUSPEND);
    flags = 0;
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(!(flags & LANE_POWERD_F_BATTERY));
    wf(cap, "73\n");
    CHECK(lane_powerd_tick(p, &flags) == 0);
    wf(cap, "8\n");
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(flags & LANE_POWERD_F_BATTERY);

    /* tapa */
    wf(cap, "73\n");
    wf(lidst, "State:      closed\n");
    flags = 0;
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(flags & LANE_POWERD_F_LID);
    CHECK(flags & LANE_POWERD_F_SUSPEND);
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(!(flags & LANE_POWERD_F_LID));
    wf(lidst, "State:      open\n");
    CHECK(lane_powerd_tick(p, &flags) == 0);
    wf(lidst, "State:      closed\n");
    flags = 0;
    CHECK(lane_powerd_tick(p, &flags) == 0);
    CHECK(flags & LANE_POWERD_F_LID);
    wf(lidst, "State:      open\n");

    /* evidencia del bus falso */
    FILE *f = fopen(result, "r");
    char line[256];
    int suspends = 0, sets = 0;
    while (f && fgets(line, sizeof line, f)) {
        if (!strncmp(line, "suspend", 7)) suspends++;
        if (!strncmp(line, "set:", 4)) sets++;
    }
    if (f) fclose(f);
    CHECK(suspends == 4);
    CHECK(sets == 1);

    /* señales PrepareForSleep */
    lane_powerd_cfg cfg2;
    memset(&cfg2, 0, sizeof cfg2);
    cfg2.power_supply_dir = sysdir;
    cfg2.lid_dir = liddir;
    snprintf(cfg2.lid_action, sizeof cfg2.lid_action, "ignore");
    lane_powerd *p2 = lane_powerd_new(bus, &cfg2);
    CHECK(p2 != NULL);
    CHECK(lane_dbus_call(bus, "org.freedesktop.login1",
                         "/org/freedesktop/login1",
                         "org.freedesktop.login1.Manager", "EmitWake", "",
                         NULL, NULL, 3000) == 0);
    int sleeping = -1;
    CHECK(lane_powerd_drain(p2, 3000, &sleeping) == 1);
    CHECK(sleeping == 1);
    CHECK(lane_dbus_call(bus, "org.freedesktop.login1",
                         "/org/freedesktop/login1",
                         "org.freedesktop.login1.Manager", "EmitWake2", "",
                         NULL, NULL, 3000) == 0);
    sleeping = -1;
    CHECK(lane_powerd_drain(p2, 3000, &sleeping) == 1);
    CHECK(sleeping == 0);
    sleeping = -1;
    CHECK(lane_powerd_drain(p2, 100, &sleeping) == 0);

    lane_powerd_free(p);
    lane_powerd_free(p2);
    lane_dbus_free(bus);
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
    unlink(buspath);
    rmdir(dir);

    printf("test_powerd: %d checks, %d fallos\n", g_n, g_fail);
    return g_fail != 0;
}
