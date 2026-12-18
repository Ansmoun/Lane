/* lane-clipd (B10) — daemon mínimo de portapapeles con historial.
 *
 * Vigila PRIMARY y CLIPBOARD; guarda cada texto nuevo en
 * ~/.cache/lane/clipboard.log (una entrada por línea con marca de
 * tiempo) y sirve el contenido actual si alguien le pide la
 * selección (p. ej. un gestor de historial). Supervisado por laned.
 */

#include "lane/clipboard.h"
#include "lane/server.h"

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void clip_log(const lane_clip_entry *e, void *ud)
{
    (void)ud;
    const char *home = getenv("HOME");
    char path[512];
    snprintf(path, sizeof path, "%.400s/.cache/lane", home && *home ? home : "/tmp");
    if (mkdir(path, 0755) != 0 && errno != EEXIST) return;
    char file[600];
    snprintf(file, sizeof file, "%.500s/clipboard.log", path);
    FILE *f = fopen(file, "a");
    if (!f) return;
    long long sec = e->at_ms / 1000;
    time_t t = (time_t)sec;
    struct tm tmv;
    localtime_r(&t, &tmv);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", &tmv);
    fprintf(f, "%s %s %s\n", stamp,
            e->selection == LANE_CLIPBOARD ? "CLIPBOARD" : "PRIMARY",
            e->text);
    fclose(f);
}

int main(void)
{
    lane_server *s = lane_server_open(NULL);
    if (!s) {
        fprintf(stderr, "lane-clipd: no pude abrir el display\n");
        return 1;
    }
    lane_clip *c = lane_clip_new(s, clip_log, NULL);
    if (!c) {
        lane_server_free(s);
        return 1;
    }
    const char *iv = getenv("LANE_CLIP_INTERVAL");
    if (iv && *iv) lane_clip_set_interval(c, atoi(iv));

    lane_server_run(s);

    lane_clip_free(c);
    lane_server_free(s);
    return 0;
}
