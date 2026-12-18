/* lane/polkit_agent — agente de autenticación PolicyKit1 (B2).
 *
 * Habla con la autoridad por lane/dbus (marshal anidado): registra el
 * agente (RegisterAuthenticationAgent), atiende method calls de
 * BeginAuthentication/CancelAuthentication y responde con
 * AuthenticationAgentResponse2. El diálogo es un lane_prompt de
 * LaneTK-C con la entry enmascarada; la verificación es un callback
 * inyectado (PAM/backend fuera de este módulo).
 */

#include "lane/polkit_agent.h"

#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lane/prompt.h"

#define AUTH_AGENT_IFACE "org.freedesktop.PolicyKit1.AuthenticationAgent"
#define AUTHORITY_IFACE "org.freedesktop.PolicyKit1.Authority"
#define AGENT_PATH "/org/lane/PolicyKitAgent"
#define DEFAULT_AUTHORITY "org.freedesktop.PolicyKit1.Authority"
#define AUTHORITY_PATH "/org/freedesktop/PolicyKit1/Authority"

struct lane_polkit_agent {
    lane_server *s;
    lane_dbus *d;
    char authority[96];
    lane_polkit_verify_fn verify;
    void *ud;
    lane_prompt *prompt;
    char action_id[128];
    char message[192];
    char cookie[96];
};

/* identidad/subject ("unix-user", {("uid", <u32>)}) para
 * AuthenticationAgentResponse2. Los lane_dbus_value deben construirse
 * en el frame del llamante: los compuestos apuntan a sus items. */
static void agent_identity(lane_dbus_value *kv, lane_dbus_value *uid_v,
                           lane_dbus_value ent2[2], lane_dbus_value *entry,
                           lane_dbus_value *arr, lane_dbus_value fields[2],
                           lane_dbus_value *out, uint32_t uid)
{
    *uid_v = lane_dbus_v_u32(uid);
    *kv = lane_dbus_v_string("uid");
    ent2[0] = *kv;
    ent2[1] = lane_dbus_v_variant("u", uid_v);
    *entry = lane_dbus_v_struct("{sv}", ent2, 2);
    *arr = lane_dbus_v_array("{sv}", entry, 1);
    fields[0] = lane_dbus_v_string("unix-user");
    fields[1] = *arr;
    *out = lane_dbus_v_struct("sa{sv}", fields, 2);
}

static int agent_send_response(lane_polkit_agent *a)
{
    uint32_t uid = (uint32_t)getuid();
    lane_dbus_value kv, uid_v, ent2[2], entry, arr, fields[2];
    lane_dbus_value ident, subj;
    agent_identity(&kv, &uid_v, ent2, &entry, &arr, fields, &ident, uid);
    lane_dbus_value kv2, uid_v2, ent2b[2], entry2, arr2, fields2[2];
    agent_identity(&kv2, &uid_v2, ent2b, &entry2, &arr2, fields2, &subj,
                   uid);
    lane_dbus_value args[3] = {
        lane_dbus_v_string(a->cookie),
        ident,
        subj,
    };
    lane_dbus_msg rep;
    return lane_dbus_call(a->d, a->authority, AUTHORITY_PATH,
                          AUTHORITY_IFACE, "AuthenticationAgentResponse2",
                          "s(sa{sv})(sa{sv})", args, &rep, 5000);
}

static void agent_cancel(lane_polkit_agent *a)
{
    a->cookie[0] = 0;
    if (a->prompt) {
        lane_prompt_close(a->prompt);
    }
}

static void agent_dialog(lane_polkit_agent *a);

static void agent_submit(lane_prompt *p, const char *text, void *ud)
{
    (void)p;
    lane_polkit_agent *a = ud;
    if (!a->verify) return;
    struct passwd *pw = getpwuid(getuid());
    const char *login = pw ? pw->pw_name : "";
    int ok = a->verify(a->action_id, a->message, login, text, a->ud);
    if (!ok) {
        /* el prompt se cierra al hacer submit: re-mostrar con la entry
         * limpia para reintentar */
        agent_dialog(a);
        return;
    }
    if (agent_send_response(a) == 0) {
        agent_cancel(a);
    }
}

static void agent_dialog(lane_polkit_agent *a)
{
    if (!a->prompt) a->prompt = lane_prompt_new(a->s, NULL);
    lane_prompt_opts po;
    memset(&po, 0, sizeof po);
    po.title = a->message[0] ? a->message : "Autenticación requerida";
    po.hint = a->action_id;
    po.mask = 1;
    po.on_submit = agent_submit;
    po.on_cancel = NULL;
    po.ud = a;
    lane_prompt_show(a->prompt, &po);
}

lane_polkit_agent *lane_polkit_agent_open(lane_server *s,
                                          const char *bus_address,
                                          const char *authority,
                                          lane_polkit_verify_fn verify,
                                          void *ud)
{
    if (!s || !verify) return NULL;
    lane_polkit_agent *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->s = s;
    a->verify = verify;
    a->ud = ud;
    snprintf(a->authority, sizeof a->authority, "%.95s",
             authority ? authority : DEFAULT_AUTHORITY);

    a->d = lane_dbus_connect(bus_address);
    if (!a->d) {
        free(a);
        return NULL;
    }

    /* subject a{sv}: {("unix-user", <variant u32 uid>)} */
    uint32_t uid = (uint32_t)getuid();
    lane_dbus_value kv, uid_v, ent2[2], entry, arr, fields[2], subj;
    agent_identity(&kv, &uid_v, ent2, &entry, &arr, fields, &subj, uid);
    lane_dbus_value args[3] = {
        subj,
        lane_dbus_v_string("C"),
        lane_dbus_v_string(AGENT_PATH),
    };
    lane_dbus_msg rep;
    if (lane_dbus_call(a->d, a->authority, AUTHORITY_PATH, AUTHORITY_IFACE,
                       "RegisterAuthenticationAgent", "a{sv}ss", args, &rep,
                       5000) != 0) {
        lane_dbus_free(a->d);
        free(a);
        return NULL;
    }
    return a;
}

void lane_polkit_agent_free(lane_polkit_agent *a)
{
    if (!a) return;
    if (a->prompt) lane_prompt_free(a->prompt);
    if (a->d) lane_dbus_free(a->d);
    free(a);
}

int lane_polkit_agent_fd(const lane_polkit_agent *a)
{
    return a && a->d ? lane_dbus_fd(a->d) : -1;
}

int lane_polkit_agent_busy(const lane_polkit_agent *a)
{
    return a && a->prompt && a->cookie[0] && lane_prompt_visible(a->prompt)
               ? 1
               : 0;
}

void lane_polkit_agent_key(lane_polkit_agent *a, uint32_t keysym,
                           const char *text)
{
    if (a && a->prompt) lane_prompt_key(a->prompt, keysym, text);
}

int lane_polkit_agent_poll(lane_polkit_agent *a, int timeout_ms)
{
    if (!a || !a->d) return -1;
    lane_dbus_msg m;
    int r = lane_dbus_next_msg(a->d, &m, timeout_ms);
    if (r < 0) return -1;
    if (r == 1 && m.type == 1 &&
        !strcmp(m.iface, AUTH_AGENT_IFACE)) {
        if (!strcmp(m.member, "BeginAuthentication")) {
            snprintf(a->action_id, sizeof a->action_id, "%.127s",
                     m.nargs > 0 && m.args[0].kind == LDB_STRING
                         ? m.args[0].v.s
                         : "");
            snprintf(a->message, sizeof a->message, "%.191s",
                     m.nargs > 1 && m.args[1].kind == LDB_STRING
                         ? m.args[1].v.s
                         : "");
            snprintf(a->cookie, sizeof a->cookie, "%.95s",
                     m.nargs > 5 && m.args[5].kind == LDB_STRING
                         ? m.args[5].v.s
                         : "");
            lane_dbus_reply(a->d, &m, NULL, "", NULL);
            agent_dialog(a);
        } else if (!strcmp(m.member, "CancelAuthentication")) {
            const char *ck = m.nargs > 0 && m.args[0].kind == LDB_STRING
                                 ? m.args[0].v.s
                                 : "";
            if (!a->cookie[0] || !strcmp(a->cookie, ck)) agent_cancel(a);
            lane_dbus_reply(a->d, &m, NULL, "", NULL);
        } else {
            lane_dbus_reply(a->d, &m,
                            "org.freedesktop.DBus.Error.UnknownMethod", "",
                            NULL);
        }
    }
    return lane_polkit_agent_busy(a);
}
