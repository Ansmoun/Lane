#pragma GCC diagnostic ignored "-Wanalyzer-malloc-leak"
#include "lane/view.h"
#include "lane/log.h"

#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int lane_view_ends_with(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    if (ls < lx) return 0;
    return strcasecmp(s + ls - lx, suffix) == 0;
}

static void lane_view_scan(lane_view *v)
{
    DIR *d = opendir(v->dir);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        if (!lane_view_ends_with(de->d_name, ".svg")) continue;
        if (v->nfiles == v->cap) {
            int ncap = v->cap ? v->cap * 2 : 16;
            char **nf = realloc(v->files, (size_t)ncap * sizeof *nf);
            if (!nf) break;
            v->files = nf;
            v->cap = ncap;
        }
        size_t need = strlen(v->dir) + strlen(de->d_name) + 2;
        if (need > 2048) continue;
        char path[2048];
        snprintf(path, need, "%s/%s", v->dir, de->d_name);
        char *dup = strdup(path);
        if (!dup) break;
        v->files[v->nfiles++] = dup;
    }
    closedir(d);
}

int lane_view_open(lane_view *v, const char *disp, const char *dir,
                   int start, int win_w, int win_h)
{
    memset(v, 0, sizeof *v);
    snprintf(v->dir, sizeof v->dir, "%s", dir ? dir : ".");

    if (lane_xwin_open_geom(&v->xw, disp, 0, 0, win_w, win_h,
                            LANE_XWIN_EVENT_INTERACTIVE) != 0)
        return -1;
    lane_xwin_set_title(&v->xw, "lane-imageview");
    lane_xwin_set_class(&v->xw, "lane-imageview", "Lane-imageview");
    if (lane_draw_init_xcb(&v->draw, &v->xw) != 0) {
        lane_xwin_close(&v->xw);
        return -1;
    }
    lane_view_scan(v);
    v->cur = start >= 0 && start < v->nfiles ? start : 0;
    return 0;
}

int lane_view_load_current(lane_view *v)
{
    if (v->img) {
        cairo_surface_destroy(v->img);
        v->img = NULL;
    }
    if (v->nfiles == 0) {
        snprintf(v->status, sizeof v->status, "%.100s: sin SVG", v->dir);
        return -1;
    }
    if (!lane_svg_available()) {
        snprintf(v->status, sizeof v->status,
                 "resvg no disponible en este sistema");
        return -1;
    }
    v->img = lane_svg_render_file(v->files[v->cur],
                                  (double)v->draw.w,
                                  (double)v->draw.h - 24);
    if (!v->img) {
        snprintf(v->status, sizeof v->status, "render fallo: %.90s",
                 v->files[v->cur]);
        return -1;
    }
    char base[96];
    const char *slash = strrchr(v->files[v->cur], '/');
    snprintf(base, sizeof base, "%s", slash ? slash + 1 : v->files[v->cur]);
    snprintf(v->status, sizeof v->status, "%d/%d  %s",
             v->cur + 1, v->nfiles, base);
    return 0;
}

void lane_view_step(lane_view *v, int delta)
{
    if (v->nfiles == 0) return;
    v->cur += delta;
    if (v->cur < 0) v->cur = v->nfiles - 1;
    if (v->cur >= v->nfiles) v->cur = 0;
    lane_view_load_current(v);
}

void lane_view_draw(lane_view *v)
{
    int w = v->draw.w, h = v->draw.h;
    lane_draw_clear(&v->draw, lane_color_rgba(0.055, 0.066, 0.090, 1.0));
    if (v->img) {
        double iw = (double)cairo_image_surface_get_width(v->img);
        double ih = (double)cairo_image_surface_get_height(v->img);
        double avail_w = (double)w - 16;
        double avail_h = (double)h - 40;
        double sc = iw > 0 && ih > 0 ? fmin(avail_w / iw, avail_h / ih) : 1.0;
        lane_draw_surface(&v->draw, v->img,
                          ((double)w - iw * sc) / 2.0, 8.0,
                          iw * sc, ih * sc);
    } else {
        lane_draw_text(&v->draw, 20, 40, "DejaVu Sans 12",
                       lane_color_rgba(0.8, 0.5, 0.5, 1.0), v->status);
    }
    lane_draw_rect(&v->draw, 0, (double)h - 22, (double)w, 22,
                   lane_color_rgba(0.13, 0.15, 0.19, 1.0));
    lane_draw_text(&v->draw, 8, (double)h - 18, "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0), v->status);
    lane_draw_text(&v->draw, (double)w - 190, (double)h - 18,
                   "DejaVu Sans 10",
                   lane_color_rgba(0.75, 0.75, 0.75, 1.0),
                   "\xe2\x86\x90/\xe2\x86\x92 navegar  q salir");
    lane_draw_flush_xcb(&v->draw);
}

void lane_view_close(lane_view *v)
{
    if (v->img) cairo_surface_destroy(v->img);
    for (int i = 0; i < v->nfiles; i++) free(v->files[i]);
    free(v->files);
    v->files = NULL;
    lane_draw_finish(&v->draw);
    lane_xwin_close(&v->xw);
}
