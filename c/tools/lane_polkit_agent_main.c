/* lane-polkit-agent — binario del agente PolicyKit1 (B2).
 *
 * Proceso propio, supervisado por laned: abre la conexión X
 * (LaneTK-C), se registra en la autoridad y atiende peticiones hasta
 * que el bus o la X se caen. La verificación de credenciales contra
 * PAM/greetd se conecta aquí (v1: backend interno por shadow si se
 * compila con LANE_POLKIT_SHADOW; si no, rechaza).
 */

#include <stdio.h>
#include <stdlib.h>

#include "lane/polkit_agent.h"
#include "lane/server.h"

static int verify_cb(const char *action_id, const char *message,
                     const char *login, const char *password, void *ud)
{
    (void)ud;
    (void)message;
    fprintf(stderr, "lane-polkit-agent: verify action=%s user=%s\n",
            action_id ? action_id : "?", login ? login : "?");
#ifdef LANE_POLKIT_SHADOW
    return lane_polkit_shadow_check(login, password) == 1;
#else
    (void)password;
    return 0;
#endif
}

int main(int argc, char **argv)
{
    const char *bus = argc > 1 ? argv[1] : NULL;
    lane_server *s = lane_server_open(NULL);
    if (!s) {
        fprintf(stderr, "lane-polkit-agent: sin conexión X\n");
        return 1;
    }
    lane_polkit_agent *a = lane_polkit_agent_open(s, bus, NULL, verify_cb,
                                                  NULL);
    if (!a) {
        fprintf(stderr, "lane-polkit-agent: no se pudo registrar el "
                        "agente en la autoridad\n");
        lane_server_free(s);
        return 1;
    }
    fprintf(stderr, "lane-polkit-agent: registrado (%d)\n",
            lane_polkit_agent_fd(a));
    for (;;) {
        int r = lane_polkit_agent_poll(a, 500);
        if (r < 0) break;
    }
    lane_polkit_agent_free(a);
    lane_server_free(s);
    return 0;
}
