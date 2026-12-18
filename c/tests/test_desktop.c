/* test_desktop — lane-desktop (B6) en Xvfb.
 *
 * Directorio temporal con fichero, subdirectorio y .desktop; verifica
 * escaneo/orden/parseo, selección, doble clic (callback on_open),
 * menú contextual (acción Actualizar refresca), teclado (Enter abre)
 * y hit-testing de celdas.
 */

#include "lane/desktop.h"
#include "lane/server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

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

#define MAX_OPENED 8

static char g_opened[MAX_OPENED][512];
static int g_opened_exec[MAX_OPENED];
static int g_opened_n = 0;

static void test_open_cb(const char *what, int is_exec, void *ud)
{
    (void)ud;
    if (g_opened_n < MAX_OPENED) {
        snprintf(g_opened[g_opened_n], sizeof g_opened[0], "%s", what);
        g_opened_exec[g_opened_n] = is_exec;
        g_opened_n++;
    }
}

int main(void)
{
    lane_server *s;
    lane_desktop *d;
    lane_desktop_cfg cfg;
    char dir[512], path[600];
    FILE *f;
    double x, y, w, h;
    int i, idx_txt, idx_dir, idx_app;

    setvbuf(stdout, NULL, _IONBF, 0);

    snprintf(dir, sizeof dir, "/tmp/lane-desktop-test-%d", (int)getpid());
    mkdir(dir, 0755);
    snprintf(path, sizeof path, "%s/hola.txt", dir);
    f = fopen(path, "w");
    if (f) fclose(f);
    snprintf(path, sizeof path, "%s/carpeta", dir);
    mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/editor.desktop", dir);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "[Desktop Entry]\nType=Application\nName=Editor de Prueba\n"
                   "Icon=edit\nExec=gedit %%f\n");
        fclose(f);
    }
    snprintf(path, sizeof path, "%s/oculto.desktop", dir);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "[Desktop Entry]\nType=Application\nName=X\n"
                   "Exec=x\nNoDisplay=true\n");
        fclose(f);
    }

    s = lane_server_open(NULL);
    if (!s) {
        printf("SKIP: sin display\n");
        return 77;
    }

    memset(&cfg, 0, sizeof cfg);
    cfg.dir = dir;
    cfg.on_open = test_open_cb;
    cfg.icon_size = 48;
    d = lane_desktop_new(s, &cfg);
    CHECK(d != NULL);
    if (!d) return 1;

    /* escaneo: 3 visibles (oculto.desktop tiene NoDisplay) */
    CHECK(lane_desktop_count(d) == 3);

    /* orden alfabético: carpeta, Editor de Prueba (Name=), hola.txt */
    idx_dir = idx_app = idx_txt = -1;
    for (i = 0; i < lane_desktop_count(d); i++) {
        const char *nm = lane_desktop_name(d, i);
        if (strcmp(nm, "carpeta") == 0) idx_dir = i;
        else if (strcmp(nm, "Editor de Prueba") == 0) idx_app = i;
        else if (strcmp(nm, "hola.txt") == 0) idx_txt = i;
    }
    CHECK(idx_dir == 0 && idx_app == 1 && idx_txt == 2);

    /* parseo del .desktop */
    CHECK(lane_desktop_is_launcher(d, idx_app));
    CHECK(!lane_desktop_is_launcher(d, idx_txt));
    CHECK(strstr(lane_desktop_path(d, idx_app), "editor.desktop") != NULL);

    /* celdas e hit-testing */
    CHECK(lane_desktop_cell(d, idx_txt, &x, &y, &w, &h) == 0);
    CHECK(w == 92.0 && h > 48.0);
    CHECK(lane_desktop_icon_at(d, x + w / 2, y + h / 2) == idx_txt);
    CHECK(lane_desktop_icon_at(d, x + w / 2, y + h + 40.0) == -1);

    /* selección + doble clic por clicks */
    lane_desktop_click(d, x + w / 2, y + h / 2);
    CHECK(lane_desktop_selected(d) == idx_txt);
    lane_desktop_click(d, x + w / 2, y + h / 2);
    CHECK(g_opened_n == 1);
    CHECK(strstr(g_opened[0], "hola.txt") != NULL && !g_opened_exec[0]);

    /* activate del launcher → Exec */
    lane_desktop_activate(d, idx_app);
    CHECK(g_opened_n == 2);
    CHECK(strcmp(g_opened[1], "gedit %f") == 0 && g_opened_exec[1]);

    /* teclado: flechas + Enter */
    lane_desktop_key(d, 0xff54); /* Down */
    lane_desktop_key(d, 0xff54); /* Down */
    CHECK(lane_desktop_selected(d) == idx_txt);
    lane_desktop_key(d, 0xff0d); /* Return */
    CHECK(g_opened_n == 3 && strstr(g_opened[2], "hola.txt") != NULL);

    /* menú contextual */
    CHECK(!lane_desktop_menu_open(d));
    lane_desktop_menu_popup(d, 400, 300);
    CHECK(lane_desktop_menu_open(d));
    lane_desktop_menu_close(d);
    CHECK(!lane_desktop_menu_open(d));

    /* acción Actualizar refresca: añadimos fichero y rescan */
    snprintf(path, sizeof path, "%s/nuevo.log", dir);
    f = fopen(path, "w");
    if (f) fclose(f);
    CHECK(lane_desktop_count(d) == 3);
    lane_desktop_menu_popup(d, 400, 300);
    lane_desktop_menu_action(d, LANE_DESKTOP_MENU_UPDATE);
    CHECK(!lane_desktop_menu_open(d));
    CHECK(lane_desktop_count(d) == 4);

    /* ventana desktop accesible y viva */
    CHECK(lane_desktop_window(d) != NULL);
    CHECK(!lane_win_is_destroyed(lane_desktop_window(d)));

    lane_desktop_free(d);
    lane_server_free(s);

    snprintf(path, sizeof path, "rm -rf '%.400s'", dir);
    if (system(path) != 0) {
    }

    printf(g_fail ? "test_desktop: %d checks, %d fallos\n"
                  : "test_desktop: %d checks, 0 fallos\n",
           g_n, g_fail);
    return g_fail ? 1 : 0;
}
