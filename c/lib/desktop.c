/* lane-desktop (B6) — escritorio renderizado sobre LaneTK-C.
 *
 * Ventana desktop-kind (EWMH _NET_WM_WINDOW_TYPE_DESKTOP) fullscreen
 * override-redirect: escanea el directorio del escritorio (XDG), dibuja
 * iconos en rejilla por columnas con etiqueta, selección, doble clic que
 * abre (xdg-open o Exec del .desktop), menú contextual lane_menutree y
 * refresco automático vía inotify.
 */

#include "lane/desktop.h"

#include "lane/draw.h"
#include "lane/icons.h"
#include "lane/inotify.h"
#include "lane/menutree.h"

#include <ctype.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#define DT_MAX 256
#define DT_NAME 192
#define DT_PATH 1024
#define DT_EXEC 512
#define DT_ICON 128

#define DT_CELL_W 92.0
#define DT_PAD 8.0
#define DT_LABEL_LINES 2

typedef struct {
    char name[DT_NAME];
    char path[DT_PATH];
    char exec[DT_EXEC];
    char icon[DT_ICON];
    int launcher;
    int is_dir;
} dt_entry;

struct lane_desktop {
    lane_server *srv;
    lane_win *win;
    lane_menutree *mt;
    lane_inotify *ino;
    lane_desktop_cfg cfg;
    char dir[DT_PATH];
    char font[64];
    int icon_size;
    double cell_h;

    dt_entry *items;
    int n, cap;
    int selected;
    int click_idx;
    long long click_ms;

    char open_what[DT_PATH];
    int open_is_exec;
    lane_draw mm;
};

static long long dt_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void dt_snip(char *dst, size_t cap, const char *src)
{
    snprintf(dst, cap, "%s", src);
}

/* ---------- parseo de .desktop ---------- */

static void dt_parse_desktop(const char *path, dt_entry *e)
{
    FILE *f = fopen(path, "r");
    char line[1024];
    int in_entry = 0;

    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        char *nl;
        char *eq;

        if (len && line[len - 1] == '\n') line[len - 1] = '\0';
        nl = line;
        while (*nl == ' ' || *nl == '\t') nl++;
        if (*nl == '\0' || *nl == '#') continue;
        if (*nl == '[') {
            in_entry = strncmp(nl, "[Desktop Entry]", 15) == 0;
            continue;
        }
        if (!in_entry) continue;
        eq = strchr(nl, '=');
        if (!eq) continue;
        *eq = '\0';
        if (strcmp(nl, "Name") == 0) {
            dt_snip(e->name, sizeof e->name, eq + 1);
        } else if (strcmp(nl, "Exec") == 0) {
            dt_snip(e->exec, sizeof e->exec, eq + 1);
            e->launcher = 1;
        } else if (strcmp(nl, "Icon") == 0) {
            dt_snip(e->icon, sizeof e->icon, eq + 1);
        } else if (strcmp(nl, "NoDisplay") == 0 &&
                   strncasecmp(eq + 1, "true", 4) == 0) {
            e->launcher = -1;
        }
    }
    fclose(f);
}

/* ---------- escaneo ---------- */

static int dt_cmp(const void *a, const void *b)
{
    const dt_entry *x = a, *y = b;
    return strcasecmp(x->name, y->name);
}

static void dt_push(lane_desktop *d, const dt_entry *e)
{
    if (d->n >= d->cap) {
        int nc = d->cap ? d->cap * 2 : 32;
        dt_entry *ni = realloc(d->items, (size_t)nc * sizeof *ni);
        if (!ni) return;
        d->items = ni;
        d->cap = nc;
    }
    d->items[d->n++] = *e;
}

void lane_desktop_rescan(lane_desktop *d)
{
    DIR *dir;
    struct dirent *de;
    if (!d) return;
    d->n = 0;
    dir = opendir(d->dir);
    if (!dir) {
        if (d->selected >= d->n) d->selected = -1;
        return;
    }
    while ((de = readdir(dir))) {
        dt_entry e;
        char path[DT_PATH];
        struct stat st;

        if (de->d_name[0] == '\0' || strcmp(de->d_name, ".") == 0 ||
            strcmp(de->d_name, "..") == 0)
            continue;
        if (de->d_name[0] == '.' && !d->cfg.show_hidden) continue;
        snprintf(path, sizeof path, "%.900s/%.100s", d->dir, de->d_name);
        if (stat(path, &st) != 0) continue;

        memset(&e, 0, sizeof e);
        dt_snip(e.name, sizeof e.name, de->d_name);
        dt_snip(e.path, sizeof e.path, path);
        e.is_dir = S_ISDIR(st.st_mode);

        if (S_ISREG(st.st_mode) && strlen(de->d_name) > 8 &&
            strcmp(de->d_name + strlen(de->d_name) - 8, ".desktop") == 0) {
            dt_parse_desktop(path, &e);
            if (e.launcher < 0) continue;
        }
        dt_push(d, &e);
    }
    closedir(dir);
    if (d->n > 1) qsort(d->items, (size_t)d->n, sizeof *d->items, dt_cmp);
    if (d->selected >= d->n) d->selected = -1;
    lane_desktop_redraw(d);
}

/* ---------- dibujo ---------- */

static void dt_layout(const lane_desktop *d, int H, int idx,
                      double *x, double *y, double *w, double *h)
{
    int rows = (int)(((double)H - 2.0 * DT_PAD) / d->cell_h);
    int col, row;

    if (rows < 1) rows = 1;
    col = idx / rows;
    row = idx % rows;
    *x = DT_PAD + (double)col * DT_CELL_W;
    *y = DT_PAD + (double)row * d->cell_h;
    *w = DT_CELL_W;
    *h = d->cell_h;
}

static void dt_draw_icon(lane_desktop *d, lane_draw *dr, const dt_entry *e,
                         double x, double y, int selected)
{
    cairo_surface_t *surf = NULL;
    double ix, iy;
    lane_color label;

    if (e->icon[0])
        surf = lane_icons_resolve(e->icon, d->icon_size);
    else if (e->is_dir)
        surf = lane_icons_resolve("folder", d->icon_size);
    if (!surf)
        surf = lane_icons_resolve("text-x-generic", d->icon_size);

    ix = x + (DT_CELL_W - (double)d->icon_size) / 2.0;
    iy = y;
    if (surf) {
        lane_draw_surface(dr, surf, ix, iy, (double)d->icon_size,
                          (double)d->icon_size);
        cairo_surface_destroy(surf);
    } else {
        lane_color box = {0.42, 0.66, 0.31, 0.45};
        lane_draw_rounded_rect(dr, ix + 4.0, iy + 4.0,
                               (double)d->icon_size - 8.0,
                               (double)d->icon_size - 8.0, 8.0, box);
    }

    if (selected) {
        lane_color sel = {0.42, 0.66, 0.31, 0.28};
        lane_draw_rounded_rect(dr, x + 2.0, y - 2.0, DT_CELL_W - 4.0,
                               d->cell_h - 4.0, 8.0, sel);
        label = lane_color_rgba(1.0, 1.0, 1.0, 1.0);
    } else {
        label = lane_color_rgba(1.0, 1.0, 1.0, 0.92);
    }
    lane_draw_text_ex(dr, x + 4.0, y + (double)d->icon_size + 4.0, d->font,
                      label, e->name, 0, DT_CELL_W - 8.0);
}

static void desktop_draw(lane_win *win, lane_draw *dr, void *ud)
{
    lane_desktop *d = ud;
    int W = 0, H = 0;
    lane_color bg = {0.06, 0.07, 0.09, 1.0};
    int i;

    (void)win;
    lane_win_geometry(d->win, NULL, NULL, &W, &H);
    if (W <= 0 || H <= 0) return;
    lane_draw_clear(dr, bg);
    for (i = 0; i < d->n; i++) {
        double x, y, w, h;
        dt_layout(d, H, i, &x, &y, &w, &h);
        dt_draw_icon(d, dr, &d->items[i], x, y, i == d->selected);
    }
    if (lane_menutree_is_open(d->mt)) {
        d->mt->parent_w = (double)W;
        d->mt->parent_h = (double)H;
        lane_menutree_draw(d->mt, dr);
    }
}

/* ---------- apertura ---------- */

static void dt_spawn(const char *argv_mode, const char *what)
{
    pid_t pid = fork();

    if (pid < 0) return;
    if (pid == 0) {
        if (argv_mode) {
            execl("/bin/sh", "sh", "-c", what, (char *)NULL);
        } else {
            execlp("xdg-open", "xdg-open", what, (char *)NULL);
        }
        _exit(127);
    }
}

static void dt_open(lane_desktop *d, int idx)
{
    dt_entry *e;
    char exec[DT_EXEC];

    if (idx < 0 || idx >= d->n) return;
    e = &d->items[idx];
    if (d->cfg.on_open) {
        d->cfg.on_open(e->launcher ? e->exec : e->path, e->launcher,
                       d->cfg.ud);
        return;
    }
    if (e->launcher && e->exec[0]) {
        dt_snip(exec, sizeof exec, e->exec);
        dt_spawn("sh", exec);
    } else {
        dt_spawn(NULL, e->path);
    }
}

/* ---------- menú ---------- */

static void dt_menu_action(int id, void *ud)
{
    lane_desktop *d = ud;

    lane_menutree_close(d->mt);
    lane_desktop_redraw(d);
    if (id == LANE_DESKTOP_MENU_UPDATE) {
        lane_desktop_rescan(d);
        return;
    }
    if (id == LANE_DESKTOP_MENU_TERMINAL) {
        const char *term = d->cfg.terminal ? d->cfg.terminal : "xterm";
        if (d->cfg.on_open) {
            d->cfg.on_open(term, 1, d->cfg.ud);
        } else {
            dt_spawn("sh", term);
        }
    }
}

/* ---------- eventos ---------- */

static void desktop_mouse(lane_win *win, double x, double y, int button,
                          int state, void *ud)
{
    lane_desktop *d = ud;

    (void)win;
    if (!(state & 1)) return; /* solo press */
    if (lane_menutree_is_open(d->mt)) {
        if (lane_menutree_press(d->mt, x, y, button)) return;
        lane_menutree_close(d->mt);
        lane_desktop_redraw(d);
    }
    if (button != 1 && button != 3) return;

    int idx = lane_desktop_icon_at(d, x, y);
    if (button == 1) {
        long long now = dt_now_ms();
        if (idx >= 0 && idx == d->click_idx &&
            now - d->click_ms < 400) {
            d->click_ms = 0;
            d->click_idx = -1;
            lane_desktop_double_click(d, x, y);
        } else {
            d->click_idx = idx;
            d->click_ms = now;
            lane_desktop_select(d, idx);
        }
    } else {
        if (idx >= 0) lane_desktop_select(d, idx);
        lane_desktop_menu_popup(d, x, y);
    }
}

static void desktop_mouse_move(lane_win *win, double x, double y, void *ud)
{
    lane_desktop *d = ud;

    (void)win;
    if (lane_menutree_is_open(d->mt)) {
        lane_menutree_mouse_move(d->mt, x, y);
        lane_desktop_redraw(d);
    }
}

static void desktop_key(lane_win *win, const lane_key *k, void *ud)
{
    lane_desktop *d = ud;

    (void)win;
    if (k->pressed) lane_desktop_key(d, k->keysym);
}

static void desktop_on_close(lane_win *win, void *ud)
{
    lane_desktop *d = ud;

    (void)win;
    d->win = NULL;
}

static void desktop_ino_cb(const char *name, void *ud)
{
    lane_desktop *d = ud;

    (void)name;
    lane_desktop_rescan(d);
}

/* ---------- API ---------- */

lane_desktop *lane_desktop_new(lane_server *s, const lane_desktop_cfg *cfg)
{
    lane_desktop *d = calloc(1, sizeof *d);
    const char *env;
    xcb_screen_t *scr;
    lane_win_opts wo;

    if (!d) return NULL;
    d->srv = s;
    if (cfg) d->cfg = *cfg;
    d->icon_size = d->cfg.icon_size > 0 ? d->cfg.icon_size : 48;
    d->cell_h = (double)d->icon_size + 8.0 +
                (double)DT_LABEL_LINES * 15.0;
    d->selected = -1;
    d->click_idx = -1;
    dt_snip(d->font, sizeof d->font,
            d->cfg.font ? d->cfg.font : "DejaVu Sans 9");

    if (d->cfg.dir && d->cfg.dir[0]) {
        dt_snip(d->dir, sizeof d->dir, d->cfg.dir);
    } else if ((env = getenv("XDG_DESKTOP_DIR")) && env[0]) {
        dt_snip(d->dir, sizeof d->dir, env);
    } else if ((env = getenv("HOME")) && env[0]) {
        snprintf(d->dir, sizeof d->dir, "%.500s/Desktop", env);
    } else {
        dt_snip(d->dir, sizeof d->dir, "/tmp");
    }

    if (d->cfg.icon_theme)
        lane_icons_set_theme(d->cfg.icon_theme);

    d->mt = lane_menutree_new();
    if (!d->mt) {
        free(d);
        return NULL;
    }
    lane_menutree_set_colors(d->mt,
                             lane_color_rgba(0.11, 0.12, 0.14, 1.0),
                             lane_color_rgba(0.87, 0.87, 0.87, 1.0),
                             lane_color_rgba(0.54, 0.56, 0.60, 1.0),
                             lane_color_rgba(0.42, 0.66, 0.31, 1.0),
                             lane_color_rgba(0.20, 0.21, 0.24, 1.0));
    lane_menutree_set_action_cb(d->mt, dt_menu_action, d);
    memset(&d->mm, 0, sizeof d->mm);
    if (lane_draw_init_image(&d->mm, 8, 8) == 0)
        lane_draw_setup_pango(&d->mm);

    lane_desktop_rescan(d);

    d->ino = lane_inotify_watch(s, d->dir,
                                LANE_IN_CREATE | LANE_IN_DELETE |
                                    LANE_IN_MOVED_FROM | LANE_IN_MOVED_TO |
                                    LANE_IN_CLOSE_WRITE | LANE_IN_ATTRIB,
                                desktop_ino_cb, d);

    scr = lane_server_screen(s);
    memset(&wo, 0, sizeof wo);
    wo.kind = LANE_WIN_DESKTOP;
    wo.override_redirect = 1;
    wo.x = 0;
    wo.y = 0;
    wo.w = scr ? (int)scr->width_in_pixels : 800;
    wo.h = scr ? (int)scr->height_in_pixels : 600;
    wo.title = "lane-desktop";
    wo.app_name = "lane";
    wo.class_name = "lane-desktop";
    wo.on_draw = desktop_draw;
    wo.on_mouse = desktop_mouse;
    wo.on_mouse_move = desktop_mouse_move;
    wo.on_key = desktop_key;
    wo.on_close = desktop_on_close;
    wo.ud = d;
    d->win = lane_win_new(s, &wo);
    if (!d->win) {
        if (d->ino) lane_inotify_close(d->ino);
        lane_menutree_free(d->mt);
        free(d->items);
        free(d);
        return NULL;
    }
    lane_win_damage_all(d->win);
    lane_win_draw(d->win);
    return d;
}

lane_win *lane_desktop_window(const lane_desktop *d)
{
    return d ? d->win : NULL;
}

int lane_desktop_count(const lane_desktop *d)
{
    return d ? d->n : 0;
}

const char *lane_desktop_name(const lane_desktop *d, int idx)
{
    if (!d || idx < 0 || idx >= d->n) return NULL;
    return d->items[idx].name;
}

const char *lane_desktop_path(const lane_desktop *d, int idx)
{
    if (!d || idx < 0 || idx >= d->n) return NULL;
    return d->items[idx].path;
}

int lane_desktop_is_launcher(const lane_desktop *d, int idx)
{
    if (!d || idx < 0 || idx >= d->n) return 0;
    return d->items[idx].launcher == 1;
}

void lane_desktop_redraw(lane_desktop *d)
{
    if (!d || !d->win || lane_win_is_destroyed(d->win)) return;
    lane_win_damage_all(d->win);
    lane_win_draw(d->win);
}

int lane_desktop_cell(const lane_desktop *d, int idx, double *x, double *y,
                      double *w, double *h)
{
    int W = 0, H = 0;

    if (!d || idx < 0 || idx >= d->n) return -1;
    if (d->win && !lane_win_is_destroyed(d->win))
        lane_win_geometry(d->win, NULL, NULL, &W, &H);
    if (W <= 0) W = 800;
    if (H <= 0) H = 600;
    dt_layout(d, H, idx, x, y, w, h);
    return 0;
}

int lane_desktop_icon_at(const lane_desktop *d, double x, double y)
{
    int i;

    if (!d) return -1;
    for (i = 0; i < d->n; i++) {
        double cx, cy, cw, ch;
        if (lane_desktop_cell(d, i, &cx, &cy, &cw, &ch) == 0 &&
            x >= cx && x < cx + cw && y >= cy && y < cy + ch)
            return i;
    }
    return -1;
}

void lane_desktop_select(lane_desktop *d, int idx)
{
    if (!d) return;
    d->selected = (idx >= 0 && idx < d->n) ? idx : -1;
    lane_desktop_redraw(d);
}

int lane_desktop_selected(const lane_desktop *d)
{
    return d ? d->selected : -1;
}

void lane_desktop_double_click(lane_desktop *d, double x, double y)
{
    lane_desktop_activate(d, lane_desktop_icon_at(d, x, y));
}

void lane_desktop_click(lane_desktop *d, double x, double y)
{
    int idx = lane_desktop_icon_at(d, x, y);
    long long now = dt_now_ms();

    if (idx >= 0 && idx == d->click_idx && now - d->click_ms < 400) {
        d->click_idx = -1;
        d->click_ms = 0;
        lane_desktop_activate(d, idx);
        return;
    }
    d->click_idx = idx;
    d->click_ms = now;
    lane_desktop_select(d, idx);
}

void lane_desktop_activate(lane_desktop *d, int idx)
{
    if (d) dt_open(d, idx);
}

int lane_desktop_menu_open(const lane_desktop *d)
{
    return d ? lane_menutree_is_open(d->mt) : 0;
}

void lane_desktop_menu_popup(lane_desktop *d, double x, double y)
{
    lane_mt_menu *root;
    int W = 0, H = 0;

    if (!d || !d->win) return;
    lane_win_geometry(d->win, NULL, NULL, &W, &H);
    d->mt->parent_w = (double)W;
    d->mt->parent_h = (double)H;
    root = lane_mt_menu_new();
    if (!root) return;
    lane_mt_add(root, "Abrir terminal", LANE_DESKTOP_MENU_TERMINAL);
    lane_mt_add(root, "Actualizar", LANE_DESKTOP_MENU_UPDATE);
    lane_menutree_show(d->mt, &d->mm, x, y, root, (double)W, (double)H);
    lane_desktop_redraw(d);
}

void lane_desktop_menu_close(lane_desktop *d)
{
    if (!d) return;
    lane_menutree_close(d->mt);
    lane_desktop_redraw(d);
}

void lane_desktop_menu_action(lane_desktop *d, int id)
{
    if (d) dt_menu_action(id, d);
}

void lane_desktop_key(lane_desktop *d, uint32_t keysym)
{
    if (!d || !d->n) return;
    switch (keysym) {
    case 0xff52: /* Up */
    case 0xff54: /* Down */
    case 0xff51: /* Left */
    case 0xff53: /* Right */
    {
        int W = 0, H = 0, rows;
        int delta = (keysym == 0xff51) ? -1 : (keysym == 0xff53) ? 1
                    : (keysym == 0xff52)              ? -1
                                                      : 1;
        (void)delta;
        if (d->win && !lane_win_is_destroyed(d->win))
            lane_win_geometry(d->win, NULL, NULL, &W, &H);
        if (W <= 0) W = 800;
        if (H <= 0) H = 600;
        rows = (int)(((double)H - 2.0 * DT_PAD) / d->cell_h);
        if (rows < 1) rows = 1;
        if (keysym == 0xff52 || keysym == 0xff54)
            delta = (keysym == 0xff52) ? -1 : 1;
        else
            delta = (keysym == 0xff51) ? -rows : rows;
        if (d->selected < 0)
            lane_desktop_select(d, delta > 0 ? 0 : d->n - 1);
        else {
            int nx = d->selected + delta;
            if (nx < 0) nx = 0;
            if (nx >= d->n) nx = d->n - 1;
            lane_desktop_select(d, nx);
        }
        break;
    }
    case 0xff0d: /* Return */
        dt_open(d, d->selected);
        break;
    default:
        break;
    }
}

void lane_desktop_free(lane_desktop *d)
{
    if (!d) return;
    if (d->win && !lane_win_is_destroyed(d->win))
        lane_win_close(d->win, "desktop liberado");
    if (d->ino) lane_inotify_close(d->ino);
    if (d->mt) lane_menutree_free(d->mt);
    if (d->mm.layout) lane_draw_finish(&d->mm);
    free(d->items);
    free(d);
}
