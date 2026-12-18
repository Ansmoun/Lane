/* test_dbus — cliente lane/dbus contra un bus D-Bus falso (elogind falso).
 *
 * El hijo hace de bus: auth EXTERNAL, Hello, AddMatch, CanSuspend,
 * Suspend (graba evidencia en un fichero), emisión de la señal
 * PrepareForSleep y error para llamadas desconocidas.
 */

#include "../lib/dbus.c"

#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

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

/* ---------- lado servidor (bus falso) ---------- */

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
                           const lane_dbus_msg *m, const char *sig,
                           const char *errname)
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
        wu8(&fields, 1);
        wsig(&fields, "o");
        wstring(&fields, "/org/freedesktop/login1");
        walign(&fields, 8);
        wu8(&fields, 2);
        wsig(&fields, "s");
        wstring(&fields, "org.freedesktop.login1.Manager");
        walign(&fields, 8);
        wu8(&fields, 3);
        wsig(&fields, "s");
        wstring(&fields, "PrepareForSleep");
    } else {
        if (m->sender[0]) {
            walign(&fields, 8);
            wu8(&fields, 6);
            wsig(&fields, "s");
            wstring(&fields, m->sender);
        }
        if (errname) {
            walign(&fields, 8);
            wu8(&fields, 4);
            wsig(&fields, "s");
            wstring(&fields, errname);
        }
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
    srv_msg_common(srv, &w, 3, m, sig, NULL);
    size_t body_off = w.len;
    if (sig && (sig[0] == 's' || sig[0] == 'o')) {
        walign(&w, 4);
        wu32(&w, (uint32_t)strlen(sval));
        wput(&w, sval, strlen(sval) + 1);
    } else if (sig && sig[0] == 'b') {
        walign(&w, 4);
        wu32(&w, 1);
    }
    srv_finish(srv, &w, body_off);
}

static void srv_error(lane_dbus *srv, const lane_dbus_msg *m,
                      const char *name)
{
    wbuf w = {0};
    srv_msg_common(srv, &w, 5, m, NULL, name);
    srv_finish(srv, &w, w.len);
}

static void srv_signal(lane_dbus *srv)
{
    wbuf w = {0};
    lane_dbus_msg dummy;
    memset(&dummy, 0, sizeof dummy);
    srv_msg_common(srv, &w, 4, &dummy, "b", NULL);
    size_t body_off = w.len;
    walign(&w, 4);
    wu32(&w, 1);
    srv_finish(srv, &w, body_off);
}

static void fake_bus(const char *path, const char *result_file,
                     int ready_fd)
{
    alarm(15);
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

    /* auth EXTERNAL: aceptar la primera línea que empiece por \0AUTH */
    char buf[128] = {0};
    size_t got = 0;
    while (got < sizeof buf - 1) {
        ssize_t r = read(cfd, buf + got, 1);
        if (r <= 0) _exit(3);
        if (buf[got] == '\n') break;
        got++;
    }
    if (strncmp(buf, "\0AUTH", 5) != 0 && strncmp(buf + 1, "AUTH", 4) != 0)
        _exit(3);
    if (write(cfd, "OK 0123456789abcdef\r\n", 21) != 21) _exit(3);
    /* BEGIN */
    got = 0;
    memset(buf, 0, sizeof buf);
    while (got < 7) {
        ssize_t r = read(cfd, buf + got, 7 - got);
        if (r <= 0) _exit(3);
        got += (size_t)r;
    }
    if (strncmp(buf, "BEGIN\r\n", 7) != 0) _exit(3);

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
        } else if (!strcmp(m.member, "CanSuspend")) {
            srv_reply(&srv, &m, "s", "yes");
        } else if (!strcmp(m.member, "Suspend")) {
            FILE *f = fopen(result_file, "w");
            if (f) {
                fprintf(f, "suspend");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "SetBrightness")) {
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, " set:%s/%s/%u",
                        m.nargs > 0 && m.args[0].kind == LDB_STRING
                            ? m.args[0].v.s : "?",
                        m.nargs > 1 && m.args[1].kind == LDB_STRING
                            ? m.args[1].v.s : "?",
                        m.nargs > 2 && m.args[2].kind == LDB_UINT32
                            ? m.args[2].v.u : 0u);
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "RegisterAgent")) {
            /* a{sv}ss: subject, locale, object_path */
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, " reg:%d:%s:%s",
                        m.nargs,
                        m.nargs > 1 && m.args[1].kind == LDB_STRING
                            ? m.args[1].v.s : "?",
                        m.nargs > 2 && m.args[2].kind == LDB_STRING
                            ? m.args[2].v.s : "?");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "AgentResponse2")) {
            /* s(sa{sv})(sa{sv}): cookie, identidad, subject */
            FILE *f = fopen(result_file, "a");
            if (f) {
                fprintf(f, " resp:%d:%s",
                        m.nargs,
                        m.nargs > 0 && m.args[0].kind == LDB_STRING
                            ? m.args[0].v.s : "?");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (!strcmp(m.member, "Fail")) {
            srv_error(&srv, &m,
                      "org.freedesktop.DBus.Error.UnknownMethod");
        } else if (!strcmp(m.member, "Emit")) {
            srv_reply(&srv, &m, NULL, NULL);
            srv_signal(&srv);
        } else {
            srv_reply(&srv, &m, NULL, NULL);
        }
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    char dir[] = "/tmp/lane-dbus-test-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char path[128], result[128], addr[160];
    snprintf(path, sizeof path, "%s/bus", dir);
    snprintf(result, sizeof result, "%s/result", dir);
    snprintf(addr, sizeof addr, "unix:path=%s", path);

    int ready[2];
    if (pipe(ready) != 0) return 1;
    pid_t pid = fork();
    if (pid == 0) {
        close(ready[0]);
        fake_bus(path, result, ready[1]);
        _exit(0);
    }
    close(ready[1]);
    char rb;
    if (read(ready[0], &rb, 1) != 1) {
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 1;
    }
    close(ready[0]);

    lane_dbus *d = lane_dbus_connect(addr);
    CHECK(d != NULL);
    if (!d) {
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 1;
    }
    CHECK(lane_dbus_fd(d) >= 0);
    CHECK(!strncmp(d->unique, ":1.0", 4));

    /* llamada con reply "s" */
    lane_dbus_msg rep;
    int r = lane_dbus_call(d, "org.freedesktop.login1",
                           "/org/freedesktop/login1",
                           "org.freedesktop.login1.Manager", "CanSuspend",
                           "", NULL, &rep, 3000);
    CHECK(r == 0);
    CHECK(rep.nargs == 1 && rep.args[0].kind == LDB_STRING &&
          !strcmp(rep.args[0].v.s, "yes"));
    CHECK(rep.type == 3 && rep.iface[0] == 0 && rep.member[0] == 0);

    /* llamada sin reply body: Suspend deja evidencia en el fichero */
    r = lane_dbus_call(d, "org.freedesktop.login1",
                       "/org/freedesktop/login1",
                       "org.freedesktop.login1.Manager", "Suspend", "",
                       NULL, NULL, 3000);
    CHECK(r == 0);
    FILE *f = fopen(result, "r");
    char line[128] = {0};
    if (f) {
        size_t n = fread(line, 1, sizeof line - 1, f);
        line[n] = 0;
        fclose(f);
    }
    CHECK(strstr(line, "suspend") != NULL);

    /* llamada con args "ssu": SetBrightness(subsystem, name, value) */
    lane_dbus_value args[3] = {
        { .kind = LDB_STRING, .v.s = "backlight" },
        { .kind = LDB_STRING, .v.s = "intel_backlight" },
        { .kind = LDB_UINT32, .v.u = 1234 },
    };
    r = lane_dbus_call(d, "org.freedesktop.login1",
                       "/org/freedesktop/login1",
                       "org.freedesktop.login1.Manager", "SetBrightness",
                       "ssu", args, NULL, 3000);
    CHECK(r == 0);
    f = fopen(result, "r");
    line[0] = 0;
    if (f) {
        size_t n = fread(line, 1, sizeof line - 1, f);
        line[n] = 0;
        fclose(f);
    }
    CHECK(strstr(line, "set:backlight/intel_backlight/1234") != NULL);

    /* error del peer */
    r = lane_dbus_call(d, "org.freedesktop.login1",
                       "/org/freedesktop/login1",
                       "org.freedesktop.login1.Manager", "Fail", "",
                       NULL, &rep, 3000);
    CHECK(r == 0);
    CHECK(rep.type == 5);
    CHECK(!strcmp(rep.error_name,
                  "org.freedesktop.DBus.Error.UnknownMethod"));

    /* señales */
    r = lane_dbus_add_match(d,
        "type='signal',interface='org.freedesktop.login1.Manager'", 3000);
    CHECK(r == 0);

    r = lane_dbus_call(d, "org.freedesktop.login1",
                       "/org/freedesktop/login1",
                       "org.freedesktop.login1.Manager", "Emit", "",
                       NULL, NULL, 3000);
    CHECK(r == 0);

    lane_dbus_msg sig;
    r = lane_dbus_next_msg(d, &sig, 3000);
    CHECK(r == 1);
    CHECK(sig.type == 4);
    CHECK(!strcmp(sig.iface, "org.freedesktop.login1.Manager"));
    CHECK(!strcmp(sig.member, "PrepareForSleep"));
    CHECK(!strcmp(sig.path, "/org/freedesktop/login1"));
    CHECK(sig.nargs == 1 && sig.args[0].kind == LDB_BOOL &&
          sig.args[0].v.b == 1);

    /* no hay más mensajes: timeout */
    r = lane_dbus_next_msg(d, &sig, 150);
    CHECK(r == 0);

    /* ---- marshal anidado (B2 polkit): a{sv}, (sa{sv}) ---- */

    lane_dbus_value uid = lane_dbus_v_u32(1000);
    lane_dbus_value kv = lane_dbus_v_string("unix-user");
    lane_dbus_value ent2[2] = { kv, lane_dbus_v_variant("u", &uid) };
    lane_dbus_value entry = lane_dbus_v_struct("{sv}", ent2, 2);
    lane_dbus_value subj = lane_dbus_v_array("{sv}", &entry, 1);
    lane_dbus_value subj_f[2] = { kv, subj };
    lane_dbus_value subj_s = lane_dbus_v_struct("sa{sv}", subj_f, 2);
    lane_dbus_value reg_args[3] = {
        subj,
        lane_dbus_v_string("C"),
        lane_dbus_v_string("/org/lane/Agent"),
    };
    CHECK(lane_dbus_call(d, NULL, "/org/freedesktop/PolicyKit1/Authority",
                         "org.freedesktop.PolicyKit1.Authority",
                         "RegisterAgent", "a{sv}ss", reg_args, &rep, 2000)
          == 0);
    CHECK(rep.type == 3);

    lane_dbus_value id_f[2] = { kv, subj };
    lane_dbus_value ident = lane_dbus_v_struct("sa{sv}", id_f, 2);
    lane_dbus_value resp_args[3] = {
        lane_dbus_v_string("cookie-123"),
        ident,
        subj_s,
    };
    CHECK(lane_dbus_call(d, NULL, "/org/freedesktop/PolicyKit1/Authority",
                         "org.freedesktop.PolicyKit1.Authority",
                         "AgentResponse2", "s(sa{sv})(sa{sv})", resp_args,
                         &rep, 2000) == 0);
    CHECK(rep.type == 3);

    FILE *rf = fopen(result, "r");
    CHECK(rf != NULL);
    if (rf) {
        char line[512] = {0};
        size_t ln = fread(line, 1, sizeof line - 1, rf);
        line[ln] = 0;
        fclose(rf);
        CHECK(strstr(line, " reg:3:C:/org/lane/Agent") != NULL);
        CHECK(strstr(line, " resp:3:cookie-123") != NULL);
    }

    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
    lane_dbus_free(d);
    unlink(path);
    rmdir(dir);

    printf("test_dbus: %d checks, %d fallos\n", g_n, g_fail);
    return g_fail != 0;
}
