/* test_polkit — agente PolicyKit1 contra una autoridad falsa (bus hijo).
 *
 * El hijo hace de autoridad: responde RegisterAuthenticationAgent,
 * envía BeginAuthentication (con a{ss} y a(sa{sv}) anidados), graba el
 * AuthenticationAgentResponse2 y contesta. El agente muestra el
 * diálogo LaneTK (Xvfb); la contraseña se inyecta con
 * lane_polkit_agent_key y el backend es el callback del propio test.
 */

#include "../lib/dbus.c"

#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lane/polkit_agent.h"
#include "lane/server.h"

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

#define AGENT_IFACE "org.freedesktop.PolicyKit1.AuthenticationAgent"
#define AGENT_PATH "/org/lane/PolicyKitAgent"

/* ---------- autoridad falsa (hijo) ---------- */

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

static void srv_msg_start(lane_dbus *srv, wbuf *w, unsigned char type,
                          unsigned char sigflag)
{
    wu8(w, 'l');
    wu8(w, type);
    wu8(w, 0);
    wu8(w, sigflag);
    wu32(w, 0);
    wu32(w, ++srv->serial);
}

static void srv_field(wbuf *fields, unsigned char code, const char *fsig,
                      const char *sval)
{
    walign(fields, 8);
    wu8(fields, code);
    wsig(fields, fsig);
    if (fsig[0] == 'g') wsig(fields, sval);
    else wstring(fields, sval);
}

static void srv_reply(lane_dbus *srv, const lane_dbus_msg *m,
                      const char *sig, const lane_dbus_value *args)
{
    wbuf w = {0};
    srv_msg_start(srv, &w, 3, 1);
    wbuf fields = {0};
    walign(&fields, 8);
    wu8(&fields, 5);
    wsig(&fields, "u");
    walign(&fields, 4);
    wu32(&fields, m->serial);
    if (m->sender[0]) srv_field(&fields, 6, "s", m->sender);
    if (sig && *sig) srv_field(&fields, 8, "g", sig);
    wu32(&w, (uint32_t)fields.len);
    walign(&w, 8);
    wput(&w, fields.p, fields.len);
    free(fields.p);
    walign(&w, 8);
    size_t body_off = w.len;
    if (args && sig && *sig) {
        int nargs = 0;
        const char *p = sig;
        while (*p) { nargs++; p = sig_skip(p); }
        wbuf body = {0};
        marshal_body(&body, sig, args, nargs);
        wput(&w, body.p, body.len);
        free(body.p);
    }
    uint32_t body_len = (uint32_t)(w.len - body_off);
    w.p[4] = (unsigned char)body_len;
    w.p[5] = (unsigned char)(body_len >> 8);
    w.p[6] = (unsigned char)(body_len >> 16);
    w.p[7] = (unsigned char)(body_len >> 24);
    srv_send(srv, &w);
}

static void srv_begin_auth(lane_dbus *srv, const char *action,
                           const char *message, const char *cookie)
{
    lane_dbus_value uid_v = lane_dbus_v_u32(1000);
    lane_dbus_value kv = lane_dbus_v_string("uid");
    lane_dbus_value ent2[2] = { kv, lane_dbus_v_variant("u", &uid_v) };
    lane_dbus_value entry = lane_dbus_v_struct("{sv}", ent2, 2);
    lane_dbus_value arr = lane_dbus_v_array("{sv}", &entry, 1);
    lane_dbus_value kuser = lane_dbus_v_string("unix-user");
    lane_dbus_value idf[2] = { kuser, arr };
    lane_dbus_value ident = lane_dbus_v_struct("sa{sv}", idf, 2);
    lane_dbus_value idents = lane_dbus_v_array("(sa{sv})", &ident, 1);
    lane_dbus_value details = lane_dbus_v_array("{ss}", NULL, 0);
    lane_dbus_value args[6] = {
        lane_dbus_v_string(action),
        lane_dbus_v_string(message),
        lane_dbus_v_string(""),
        details,
        idents,
        lane_dbus_v_string(cookie),
    };

    wbuf w = {0};
    srv_msg_start(srv, &w, 1, 1);
    wbuf fields = {0};
    srv_field(&fields, 1, "o", AGENT_PATH);
    srv_field(&fields, 2, "s", AGENT_IFACE);
    srv_field(&fields, 3, "s", "BeginAuthentication");
    srv_field(&fields, 8, "g", "sssa{ss}a(sa{sv})s");
    wu32(&w, (uint32_t)fields.len);
    walign(&w, 8);
    wput(&w, fields.p, fields.len);
    free(fields.p);
    walign(&w, 8);
    size_t body_off = w.len;
    wbuf body = {0};
    marshal_body(&body, "sssa{ss}a(sa{sv})s", args, 6);
    wput(&w, body.p, body.len);
    free(body.p);
    uint32_t body_len = (uint32_t)(w.len - body_off);
    w.p[4] = (unsigned char)body_len;
    w.p[5] = (unsigned char)(body_len >> 8);
    w.p[6] = (unsigned char)(body_len >> 16);
    w.p[7] = (unsigned char)(body_len >> 24);
    srv_send(srv, &w);
}

static int srv_read_msg(lane_dbus *srv, lane_dbus_msg *m, int timeout_ms)
{
    if (srv->rlen < 16 && rd_need(srv, 16, timeout_ms) != 0) return -1;
    size_t total = msg_total(srv->rbuf);
    if (rd_need(srv, total, timeout_ms) != 0) return -1;
    if (parse_msg(srv, m) != 0) return -1;
    rd_consume(srv, total);
    return 0;
}

static void fake_authority(const char *bus_path, const char *result_path,
                           int ready_fd)
{
    unlink(bus_path);
    int lfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (lfd < 0) _exit(2);
    struct sockaddr_un sa;
    memset(&sa, 0, sizeof sa);
    sa.sun_family = AF_UNIX;
    snprintf(sa.sun_path, sizeof sa.sun_path, "%.107s", bus_path);
    if (bind(lfd, (struct sockaddr *)&sa, sizeof sa) < 0) _exit(2);
    if (listen(lfd, 1) < 0) _exit(2);
    if (write(ready_fd, "r", 1) != 1) _exit(2);

    int cfd = accept(lfd, NULL, NULL);
    if (cfd < 0) _exit(2);

    char resp[64] = {0};
    size_t got = 0;
    while (got < sizeof resp - 1) {
        ssize_t r = read(cfd, resp + got, 1);
        if (r <= 0) _exit(2);
        if (resp[got] == '\n') break;
        got++;
    }
    if (write(cfd, "OK 1234abcd\r\n", 13) < 0) _exit(2);
    /* BEGIN */
    char begin[8] = {0};
    size_t bg = 0;
    while (bg < 7) {
        ssize_t r = read(cfd, begin + bg, 7 - bg);
        if (r <= 0) _exit(2);
        bg += (size_t)r;
    }
    if (strncmp(begin, "BEGIN\r\n", 7) != 0) _exit(2);

    lane_dbus srv;
    memset(&srv, 0, sizeof srv);
    srv.fd = cfd;
    srv.rcap = 4096;
    srv.rbuf = malloc(srv.rcap);
    if (!srv.rbuf) _exit(3);
    snprintf(srv.unique, sizeof srv.unique, "%s", "org.freedesktop.PolicyKit1.Authority");

    int begun = 0;
    for (;;) {
        lane_dbus_msg m;
        if (srv_read_msg(&srv, &m, 10000) != 0) _exit(0);
        if (m.type == 1 && !strcmp(m.member, "Hello")) {
            lane_dbus_value v = lane_dbus_v_string(":1.0");
            srv_reply(&srv, &m, "s", &v);
        } else if (m.type == 1 && !strcmp(m.member, "RegisterAuthenticationAgent")) {
            FILE *f = fopen(result_path, "a");
            if (f) {
                fprintf(f, "reg:%d:%s:%s\n", m.nargs,
                        m.nargs > 1 && m.args[1].kind == LDB_STRING
                            ? m.args[1].v.s : "?",
                        m.nargs > 2 && m.args[2].kind == LDB_STRING
                            ? m.args[2].v.s : "?");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
            if (!begun) {
                begun = 1;
                srv_begin_auth(&srv,
                               "org.freedesktop.policykit.exec",
                               "Autenticación requerida para continuar",
                               "ck-4242");
            }
        } else if (m.type == 1 &&
                   !strcmp(m.member, "AuthenticationAgentResponse2")) {
            FILE *f = fopen(result_path, "a");
            if (f) {
                fprintf(f, "resp:%d:%s\n", m.nargs,
                        m.nargs > 0 && m.args[0].kind == LDB_STRING
                            ? m.args[0].v.s : "?");
                fclose(f);
            }
            srv_reply(&srv, &m, NULL, NULL);
        } else if (m.type == 1 && !strcmp(m.member, "AddMatch")) {
            srv_reply(&srv, &m, NULL, NULL);
        } else if (m.type == 1) {
            srv_reply(&srv, &m, NULL, NULL);
        }
    }
}

/* ---------- backend falso de verificación ---------- */

static int g_verify_calls = 0;
static char g_good_pass[] = "secreto";

static int fake_verify(const char *action_id, const char *message,
                       const char *login, const char *password, void *ud)
{
    (void)ud;
    g_verify_calls++;
    if (g_verify_calls == 1) {
        printf("verify: action=%s msg=%.30s login=%s\n",
               action_id ? action_id : "?", message ? message : "?",
               login ? login : "?");
    }
    return password && !strcmp(password, g_good_pass);
}

static void type_pass(lane_polkit_agent *a, const char *s)
{
    for (const char *c = s; *c; c++)
        lane_polkit_agent_key(a, (uint32_t)(unsigned char)*c, c);
}

#define K_RETURN 0xff0du
#define K_BACKSPACE 0xff08u

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    char dir[] = "/tmp/lane-polkit-test-XXXXXX";
    if (!mkdtemp(dir)) return 1;
    char bus_path[160], result[160], addr[192];
    snprintf(bus_path, sizeof bus_path, "%s/bus", dir);
    snprintf(result, sizeof result, "%s/result", dir);
    snprintf(addr, sizeof addr, "unix:path=%s", bus_path);

    int ready[2];
    if (pipe(ready) != 0) return 1;
    pid_t pid = fork();
    if (pid == 0) {
        close(ready[0]);
        fake_authority(bus_path, result, ready[1]);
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

    lane_server *s = lane_server_open(NULL);
    CHECK(s != NULL);
    if (!s) {
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 1;
    }

    lane_polkit_agent *a = lane_polkit_agent_open(s, addr,
                                                  "org.freedesktop.PolicyKit1.Authority",
                                                  fake_verify, NULL);
    CHECK(a != NULL);
    CHECK(lane_polkit_agent_fd(a) >= 0);
    if (!a) {
        lane_server_free(s);
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return 1;
    }
    CHECK(lane_polkit_agent_busy(a) == 0);

    /* BeginAuthentication llega → diálogo visible */
    int r = lane_polkit_agent_poll(a, 3000);
    CHECK(r == 1);
    CHECK(lane_polkit_agent_busy(a) == 1);

    /* contraseña incorrecta: el diálogo persiste */
    type_pass(a, "mala");
    lane_polkit_agent_key(a, K_RETURN, "\r");
    CHECK(g_verify_calls == 1);
    CHECK(lane_polkit_agent_busy(a) == 1);

    /* borrar y contraseña correcta → AuthenticationAgentResponse2 y
     * diálogo cerrado */
    for (int i = 0; i < 16; i++)
        lane_polkit_agent_key(a, K_BACKSPACE, "\b");
    type_pass(a, g_good_pass);
    lane_polkit_agent_key(a, K_RETURN, "\r");
    CHECK(g_verify_calls == 2);
    CHECK(lane_polkit_agent_busy(a) == 0);

    /* evidencia del lado de la autoridad */
    FILE *f = fopen(result, "r");
    CHECK(f != NULL);
    if (f) {
        char line[512] = {0};
        size_t ln = fread(line, 1, sizeof line - 1, f);
        line[ln] = 0;
        fclose(f);
        CHECK(strstr(line, "reg:3:C:/org/lane/PolicyKitAgent") != NULL);
        CHECK(strstr(line, "resp:3:ck-4242") != NULL);
    }

    lane_polkit_agent_free(a);
    lane_server_free(s);
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
    unlink(bus_path);
    unlink(result);
    rmdir(dir);

    printf("test_polkit: %d checks, %d fallos\n", g_n, g_fail);
    return g_fail != 0;
}
