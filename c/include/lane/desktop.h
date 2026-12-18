#ifndef LANE_DESKTOP_H
#define LANE_DESKTOP_H

#include "lane/server.h"
#include "lane/window.h"

#ifdef __cplusplus
extern "C" {
#endif

/* lane-desktop (B6) — escritorio renderizado sobre LaneTK-C.
 *
 * Ventana LANE_WIN_DESKTOP fullscreen: iconos del directorio del
 * usuario en rejilla por columnas, selección con clic, apertura con
 * doble clic (callback o xdg-open/Exec), menú contextual (menutree)
 * y refresco por inotify al cambiar el directorio.
 */

typedef struct lane_desktop lane_desktop;

/* Acción de apertura: path del icono (fichero) o Exec del .desktop.
 * NULL en cfg → xdg-open (ficheros) o sh -c Exec (launchers). */
typedef void (*lane_desktop_open_fn)(const char *what, int is_exec,
                                     void *ud);

/* IDs de acciones del menú contextual. */
#define LANE_DESKTOP_MENU_TERMINAL 1
#define LANE_DESKTOP_MENU_UPDATE 2

typedef struct {
    const char *dir;        /* NULL → XDG_DESKTOP_DIR o ~/Desktop */
    const char *font;       /* NULL → "DejaVu Sans 9" */
    const char *icon_theme; /* NULL → tema activo de lane_icons */
    const char *terminal;   /* NULL → "xterm" */
    int icon_size;          /* 0 → 48 */
    int show_hidden;        /* mostrar ficheros punto */
    lane_desktop_open_fn on_open;
    void *ud;
} lane_desktop_cfg;

lane_desktop *lane_desktop_new(lane_server *s, const lane_desktop_cfg *cfg);
void lane_desktop_free(lane_desktop *d);

lane_win *lane_desktop_window(const lane_desktop *d);

/* Contenido actual (rejilla ordenada por nombre). */
int lane_desktop_count(const lane_desktop *d);
const char *lane_desktop_name(const lane_desktop *d, int idx);
const char *lane_desktop_path(const lane_desktop *d, int idx);
int lane_desktop_is_launcher(const lane_desktop *d, int idx);

void lane_desktop_rescan(lane_desktop *d);
void lane_desktop_redraw(lane_desktop *d);

/* Geometría de la celda del icono idx (para hit-testing externo). */
int lane_desktop_cell(const lane_desktop *d, int idx, double *x, double *y,
                      double *w, double *h);

/* Índice del icono bajo (x,y) o -1. */
int lane_desktop_icon_at(const lane_desktop *d, double x, double y);

void lane_desktop_select(lane_desktop *d, int idx);
int lane_desktop_selected(const lane_desktop *d);
void lane_desktop_click(lane_desktop *d, double x, double y);
void lane_desktop_double_click(lane_desktop *d, double x, double y);
void lane_desktop_activate(lane_desktop *d, int idx);

int lane_desktop_menu_open(const lane_desktop *d);
void lane_desktop_menu_popup(lane_desktop *d, double x, double y);
void lane_desktop_menu_close(lane_desktop *d);
void lane_desktop_menu_action(lane_desktop *d, int id);

/* Inyección de teclado (flechas mueven selección, Enter abre). */
void lane_desktop_key(lane_desktop *d, uint32_t keysym);

#ifdef __cplusplus
}
#endif

#endif
