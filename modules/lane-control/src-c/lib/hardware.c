/* hardware de sesión para lane-control (B8 pantallas + B9 teclado).
 *
 * Todo el parseo es puro (testeable sin X); los apply son fork/exec
 * directos de setxkbmap/xrandr sin shell, fail-soft si faltan.
 */

#include "lane/hardware.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* ---------- utilidades ---------- */

static void hw_trim(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' ||
                 s[n - 1] == '\r'))
        s[--n] = '\0';
    size_t off = 0;
    while (s[off] == ' ' || s[off] == '\t') off++;
    if (off) memmove(s, s + off, n - off + 1);
}

static int hw_run_wait(char *const argv[])
{
    if (!argv || !argv[0]) return -1;
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) return -1;
    if (WIFEXITED(st)) return WEXITSTATUS(st) == 0 ? 0 : -1;
    return -1;
}

/* captura stdout de un comando; devuelve 0 ok, -1 fallo.
 * `argv` termina en NULL. Captura hasta cap-1 bytes. */
static int hw_capture(char *const argv[], char *out, size_t cap)
{
    if (!argv || !argv[0]) return -1;
    int fds[2];
    if (pipe(fds) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], STDOUT_FILENO);
        close(fds[1]);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(fds[1]);
    size_t len = 0;
    if (cap > 0) out[0] = '\0';
    char buf[512];
    ssize_t r;
    while ((r = read(fds[0], buf, sizeof buf)) > 0) {
        size_t take = (size_t)r;
        if (len + take > cap - 1) take = cap - 1 - len;
        if (take) {
            memcpy(out + len, buf, take);
            len += take;
        }
        if (len >= cap - 1) break;
    }
    close(fds[0]);
    out[len] = '\0';
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) return -1;
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) return -1;
    return 0;
}

/* ---------- teclado (B9) ---------- */

int lane_kbd_parse_query(const char *out, lane_kbd_state *st)
{
    if (!out || !st) return -1;
    memset(st, 0, sizeof *st);
    st->current = -1;

    char line[512];
    const char *p = out;
    while (*p) {
        size_t n = 0;
        while (p[n] && p[n] != '\n' && n < sizeof line - 1) n++;
        memcpy(line, p, n);
        line[n] = '\0';
        p += n;
        if (*p == '\n') p++;

        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';
        char *key = line;
        char *val = colon + 1;
        hw_trim(key);
        hw_trim(val);
        if (!strcmp(key, "layout")) {
            char tmp[128];
            snprintf(tmp, sizeof tmp, "%s", val);
            char *save = NULL;
            for (char *tok = strtok_r(tmp, ",", &save); tok &&
                 st->n < LANE_KBD_MAX;
                 tok = strtok_r(NULL, ",", &save)) {
                char *t = tok;
                while (*t == ' ') t++;
                hw_trim(t);
                if (*t) {
                    snprintf(st->layouts[st->n],
                             sizeof st->layouts[0], "%s", t);
                    st->n++;
                }
            }
        } else if (!strcmp(key, "variant")) {
            snprintf(st->variant, sizeof st->variant, "%s", val);
        } else if (!strcmp(key, "model")) {
            snprintf(st->model, sizeof st->model, "%s", val);
        } else if (!strcmp(key, "options")) {
            snprintf(st->options, sizeof st->options, "%s", val);
        }
    }
    if (st->n > 0) st->current = 0;
    return 0;
}

int lane_kbd_query(lane_kbd_state *st)
{
    char buf[2048];
    char *argv[] = { "setxkbmap", "-query", NULL };
    if (hw_capture(argv, buf, sizeof buf) != 0) return -1;
    return lane_kbd_parse_query(buf, st);
}

int lane_kbd_index_of(const lane_kbd_state *st, const char *layout)
{
    if (!st || !layout) return -1;
    for (int i = 0; i < st->n; i++) {
        if (!strcmp(st->layouts[i], layout)) return i;
    }
    return -1;
}

int lane_kbd_switch_cmd(const lane_kbd_state *st, int idx, char *out,
                        size_t cap)
{
    if (!st || idx < 0 || idx >= st->n || !out || cap == 0) return -1;
    int n;
    if (st->variant[0] && strcmp(st->variant, "(null)") != 0)
        n = snprintf(out, cap, "setxkbmap -layout %s -variant %s",
                     st->layouts[idx], st->variant);
    else
        n = snprintf(out, cap, "setxkbmap -layout %s", st->layouts[idx]);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

int lane_kbd_apply(lane_kbd_state *st, int idx)
{
    char cmd[256];
    if (lane_kbd_switch_cmd(st, idx, cmd, sizeof cmd) != 0) return -1;

    char *save = NULL;
    char *argv[16];
    int argc = 0;
    for (char *tok = strtok_r(cmd, " ", &save);
         tok && argc < 15; tok = strtok_r(NULL, " ", &save))
        argv[argc++] = tok;
    if (argc < 3 || strcmp(argv[0], "setxkbmap") != 0) return -1;
    argv[argc] = NULL;

    int rv = hw_run_wait(argv);
    if (rv == 0) st->current = idx;
    return rv;
}

/* ---------- pantallas (B8) ---------- */

int lane_screens_modes_parse(const char *xrandr_out, const char *output,
                             lane_screen_mode *out, int max)
{
    if (!xrandr_out || !output || !out || max <= 0) return -1;
    int n = 0;
    int in_target = 0;

    char line[512];
    const char *p = xrandr_out;
    while (*p) {
        size_t ln = 0;
        while (p[ln] && p[ln] != '\n' && ln < sizeof line - 1) ln++;
        memcpy(line, p, ln);
        line[ln] = '\0';
        p += ln;
        if (*p == '\n') p++;

        if (!strncmp(line, "Screen ", 7)) continue;
        if (line[0] != ' ' && line[0] != '\t' && line[0] != '\0') {
            /* cabecera de output: "DP-1 connected primary 1920x1080+0+0 ..." */
            char name[64] = "";
            char conn[32] = "";
            if (sscanf(line, "%63s %31s", name, conn) >= 1 &&
                !strcmp(name, output)) {
                in_target = strcmp(conn, "connected") == 0;
            } else {
                in_target = 0;
            }
            continue;
        }
        if (!in_target) continue;

        int w = 0, h = 0;
        char rates[256] = "";
        /* "   1920x1080     60.00*+  59.94    50.00" */
        if (sscanf(line, " %dx%d %255[^\n]", &w, &h, rates) >= 2 &&
            w > 0 && h > 0) {
            lane_screen_mode m;
            memset(&m, 0, sizeof m);
            m.w = w;
            m.h = h;
            char *first = rates;
            while (*first == ' ') first++;
            char *end = first;
            while (*end && *end != ' ') end++;
            size_t rl = (size_t)(end - first);
            if (rl >= sizeof m.rate) rl = sizeof m.rate - 1;
            memcpy(m.rate, first, rl);
            m.rate[rl] = '\0';
            m.current = strchr(first, '*') != NULL;
            m.preferred = strchr(first, '+') != NULL;
            /* quitar marcas del rate guardado */
            char *clean = m.rate;
            char *w2 = m.rate;
            while (*clean) {
                if (*clean != '*' && *clean != '+') *w2++ = *clean;
                clean++;
            }
            *w2 = '\0';
            if (n < max) out[n++] = m;
        }
    }
    return n;
}

static int hw_xrandr_cmd(char *out, size_t cap, const char *output,
                         const char *what, const char *arg)
{
    if (!output || !what || !out || cap == 0) return -1;
    int n = snprintf(out, cap, "xrandr --output %s --%s %s", output, what,
                     arg ? arg : "");
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

int lane_xrandr_mode_cmd(const char *output, int w, int h, char *out,
                         size_t cap)
{
    char mode[32];
    snprintf(mode, sizeof mode, "%dx%d", w, h);
    return hw_xrandr_cmd(out, cap, output, "mode", mode);
}

int lane_xrandr_rotate_cmd(const char *output, const char *rot, char *out,
                           size_t cap)
{
    if (strcmp(rot, "normal") && strcmp(rot, "left") &&
        strcmp(rot, "right") && strcmp(rot, "inverted"))
        return -1;
    return hw_xrandr_cmd(out, cap, output, "rotate", rot);
}

int lane_xrandr_pair_cmd(const char *out_a, int ax, int ay, int aw,
                         const char *out_b, char *cmd, size_t cap)
{
    if (!out_a || !out_b || !cmd || cap == 0) return -1;
    int n = snprintf(cmd, cap,
                     "xrandr --output %s --pos %dx%d --output %s --pos %dx%d --auto",
                     out_a, ax, ay, out_b, ax + aw, ay);
    return (n > 0 && (size_t)n < cap) ? 0 : -1;
}

int lane_xrandr_apply(const char *cmd)
{
    if (!cmd || strncmp(cmd, "xrandr", 6) != 0) return -1;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", cmd);
    char *save = NULL;
    char *argv[24];
    int argc = 0;
    for (char *tok = strtok_r(buf, " ", &save);
         tok && argc < 23; tok = strtok_r(NULL, " ", &save))
        argv[argc++] = tok;
    if (argc < 2 || strcmp(argv[0], "xrandr") != 0) return -1;
    argv[argc] = NULL;
    return hw_run_wait(argv);
}
