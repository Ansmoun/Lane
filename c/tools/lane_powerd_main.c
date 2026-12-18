/* lane-powerd — daemon de energía de Lane (B3).
 *
 * Habla con elogind (org.freedesktop.login1) por lane/dbus, monitoriza
 * batería/tapa y aplica la acción configurada en batería baja o tapa
 * cerrada. Config por argv:
 *
 *   lane-powerd [--low-pct N] [--low-action suspend|none]
 *               [--lid-action suspend|ignore] [--poll-ms N]
 *               [--bus ADDRESS]   (default: bus del sistema)
 *
 * El brillo y el OSD de volumen/brillo viven en el lado LaneTK (B7):
 * lane-powerd expone SetBrightness a quien se lo pida vía elogind y
 * reacciona a PrepareForSleep.
 */

#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lane/powerd.h"

static volatile sig_atomic_t g_stop = 0;

static void on_term(int sig)
{
    (void)sig;
    g_stop = 1;
}

int main(int argc, char **argv)
{
    lane_powerd_cfg cfg;
    memset(&cfg, 0, sizeof cfg);
    const char *bus_addr = getenv("DBUS_SYSTEM_BUS_ADDRESS");

    int opt;
    while ((opt = getopt(argc, argv, "l:a:i:p:b:")) != -1) {
        switch (opt) {
        case 'l': cfg.low_pct = atoi(optarg); break;
        case 'a':
            snprintf(cfg.low_action, sizeof cfg.low_action, "%.15s", optarg);
            break;
        case 'i':
            snprintf(cfg.lid_action, sizeof cfg.lid_action, "%.15s", optarg);
            break;
        case 'p': cfg.poll_ms = atoi(optarg); break;
        case 'b': bus_addr = optarg; break;
        default:
            fprintf(stderr,
                    "uso: lane-powerd [-l low_pct] [-a low_action] "
                    "[-i lid_action] [-p poll_ms] [-b bus]\n");
            return 1;
        }
    }

    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);
    signal(SIGPIPE, SIG_IGN);

    lane_dbus *bus = lane_dbus_connect(bus_addr);
    if (!bus) {
        fprintf(stderr, "lane-powerd: sin bus D-Bus (%s)\n",
                bus_addr ? bus_addr : "sistema");
        return 1;
    }
    if (lane_dbus_add_match(bus,
            "type='signal',sender='org.freedesktop.login1',"
            "interface='org.freedesktop.login1.Manager',"
            "member='PrepareForSleep'", 3000) != 0)
        fprintf(stderr, "lane-powerd: AddMatch falló (seguimos sin señal)\n");

    lane_powerd *p = lane_powerd_new(bus, &cfg);
    if (!p) {
        lane_dbus_free(bus);
        return 1;
    }

    fprintf(stderr, "lane-powerd: arriba (low=%d%% %s, lid=%s)\n",
            cfg.low_pct ? cfg.low_pct : 15,
            cfg.low_action[0] ? cfg.low_action : "suspend",
            cfg.lid_action[0] ? cfg.lid_action : "suspend");

    while (!g_stop) {
        unsigned flags = 0;
        lane_powerd_tick(p, &flags);
        if (flags & LANE_POWERD_F_SUSPEND)
            fprintf(stderr, "lane-powerd: suspend\n");
        for (int i = 0; i < 10 && !g_stop; i++) {
            int sleeping = 0;
            int r = lane_powerd_drain(p, cfg.poll_ms / 10, &sleeping);
            if (r < 0) {
                fprintf(stderr, "lane-powerd: bus perdido\n");
                goto out;
            }
            if (r > 0)
                fprintf(stderr, "lane-powerd: sleep %s\n",
                        sleeping ? "enter" : "leave");
        }
    }
out:
    fprintf(stderr, "lane-powerd: saliendo\n");
    lane_powerd_free(p);
    lane_dbus_free(bus);
    return 0;
}
