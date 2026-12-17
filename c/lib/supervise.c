#include "lane/supervise.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "lane/log.h"

static long lane_sup_now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

typedef struct {
    char name[128];
    char *cmd;
    int respawn;
    pid_t pid;
    int running;
    int started_once;
    long backoff_ms;
    long next_restart_ms;
} lane_module;

struct lane_supervisor {
    lane_module *m;
    int n, cap;
};

static const long LANE_BACKOFF_BASE = 1000;
static const long LANE_BACKOFF_MAX = 30000;

lane_supervisor *lane_supervisor_new(void)
{
    return calloc(1, sizeof(lane_supervisor));
}

void lane_supervisor_free(lane_supervisor *s)
{
    if (!s) return;
    for (int i = 0; i < s->n; i++) free(s->m[i].cmd);
    free(s->m);
    free(s);
}

int lane_supervisor_add(lane_supervisor *s, const char *name, const char *cmd, int respawn)
{
    if (!name || !cmd || !*cmd) return -1;
    if (s->n == s->cap) {
        int cap = s->cap ? s->cap * 2 : 8;
        lane_module *nm = realloc(s->m, (size_t)cap * sizeof *nm);
        if (!nm) return -1;
        s->m = nm;
        s->cap = cap;
    }
    lane_module *m = &s->m[s->n++];
    snprintf(m->name, sizeof m->name, "%s", name);
    m->cmd = strdup(cmd);
    m->respawn = respawn;
    m->pid = -1;
    m->running = 0;
    m->started_once = 0;
    m->backoff_ms = LANE_BACKOFF_BASE;
    m->next_restart_ms = 0;
    return m->cmd ? 0 : -1;
}

static int lane_module_spawn(lane_module *m)
{
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        signal(SIGHUP, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        execl("/bin/sh", "sh", "-c", m->cmd, (char *)NULL);
        _exit(127);
    }
    m->pid = pid;
    m->running = 1;
    m->started_once = 1;
    LANE_LOGI("laned", "módulo %s arrancado (pid %d)", m->name, (int)pid);
    return 0;
}

int lane_supervisor_start(lane_supervisor *s)
{
    int ok = 0;
    for (int i = 0; i < s->n; i++)
        if (lane_module_spawn(&s->m[i]) == 0) ok++;
    return ok;
}

int lane_supervisor_reap(lane_supervisor *s, long now_ms)
{
    int reaped = 0;
    for (;;) {
        int status = 0;
        pid_t pid = waitpid(-1, &status, WNOHANG);
        if (pid <= 0) break;
        reaped++;
        for (int i = 0; i < s->n; i++) {
            lane_module *m = &s->m[i];
            if (m->pid != pid || !m->running) continue;
            m->running = 0;
            int code = WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
            LANE_LOGW("laned", "módulo %s murió (pid %d, estado %d)", m->name, (int)pid, code);
            if (m->respawn) {
                long now = now_ms >= 0 ? now_ms : lane_sup_now();
                m->next_restart_ms = now + m->backoff_ms;
                m->backoff_ms = m->backoff_ms < LANE_BACKOFF_MAX ? m->backoff_ms * 2 : LANE_BACKOFF_MAX;
            }
            break;
        }
    }
    return reaped;
}

int lane_supervisor_due(lane_supervisor *s, long now_ms)
{
    long now = now_ms >= 0 ? now_ms : lane_sup_now();
    int fired = 0;
    for (int i = 0; i < s->n; i++) {
        lane_module *m = &s->m[i];
        if (m->running || !m->respawn || !m->started_once) continue;
        if (now >= m->next_restart_ms) {
            if (lane_module_spawn(m) == 0) {
                m->backoff_ms = LANE_BACKOFF_BASE;
                fired++;
            }
        }
    }
    return fired;
}

int lane_supervisor_stop_all(lane_supervisor *s)
{
    int sent = 0;
    for (int i = 0; i < s->n; i++) {
        if (s->m[i].running && s->m[i].pid > 0) {
            kill(s->m[i].pid, SIGTERM);
            sent++;
        }
    }
    return sent;
}

int lane_supervisor_alive(const lane_supervisor *s, const char *name)
{
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->m[i].name, name)) return s->m[i].running;
    return -1;
}

int lane_supervisor_count_alive(const lane_supervisor *s)
{
    int alive = 0;
    for (int i = 0; i < s->n; i++)
        if (s->m[i].running) alive++;
    return alive;
}

int lane_supervisor_set_cmd(lane_supervisor *s, const char *name,
                            const char *cmd, int respawn)
{
    if (!s || !name || !cmd || !*cmd) return -1;
    for (int i = 0; i < s->n; i++) {
        lane_module *m = &s->m[i];
        if (strcmp(m->name, name) != 0) continue;
        if (strcmp(m->cmd, cmd) == 0) {
            m->respawn = respawn;
            return 0;
        }
        char *nc = strdup(cmd);
        if (!nc) return -1;
        if (m->running && m->pid > 0) kill(m->pid, SIGTERM);
        m->running = 0;
        m->respawn = respawn;
        m->backoff_ms = LANE_BACKOFF_BASE;
        m->next_restart_ms = 0;
        free(m->cmd);
        m->cmd = nc;
        lane_module_spawn(m);
        return 1;
    }
    return -1;
}

int lane_supervisor_remove(lane_supervisor *s, const char *name)
{
    if (!s || !name) return -1;
    for (int i = 0; i < s->n; i++) {
        lane_module *m = &s->m[i];
        if (strcmp(m->name, name) != 0) continue;
        if (m->running && m->pid > 0) kill(m->pid, SIGTERM);
        m->running = 0;
        m->respawn = 0;
        return 0;
    }
    return -1;
}

pid_t lane_supervisor_pid(const lane_supervisor *s, const char *name)
{
    if (!s || !name) return -1;
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->m[i].name, name)) return s->m[i].pid;
    return -1;
}

int lane_supervisor_start_one(lane_supervisor *s, const char *name)
{
    if (!s || !name) return -1;
    for (int i = 0; i < s->n; i++)
        if (!strcmp(s->m[i].name, name))
            return s->m[i].running ? 0 : lane_module_spawn(&s->m[i]);
    return -1;
}

int lane_supervisor_count(const lane_supervisor *s)
{
    return s ? s->n : 0;
}

const char *lane_supervisor_name(const lane_supervisor *s, int i)
{
    if (!s || i < 0 || i >= s->n) return NULL;
    return s->m[i].name;
}
