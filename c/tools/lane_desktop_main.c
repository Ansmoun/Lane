/* lane-desktop — binario del módulo de escritorio (B6).
 *
 * Abre la ventana desktop (iconos + menú contextual) sobre LaneTK-C y
 * corre el event loop. Se supervisa desde laned como cualquier módulo.
 */

#include "lane/desktop.h"
#include "lane/server.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    lane_server *s;
    lane_desktop *d;
    lane_desktop_cfg cfg;
    const char *dir = NULL;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc)
            dir = argv[++i];
    }

    s = lane_server_open(NULL);
    if (!s) {
        fprintf(stderr, "lane-desktop: no pude abrir el display\n");
        return 1;
    }

    memset(&cfg, 0, sizeof cfg);
    cfg.dir = dir;
    d = lane_desktop_new(s, &cfg);
    if (!d) {
        fprintf(stderr, "lane-desktop: no pude crear el escritorio\n");
        lane_server_free(s);
        return 1;
    }

    lane_server_run(s);

    lane_desktop_free(d);
    lane_server_free(s);
    return 0;
}
