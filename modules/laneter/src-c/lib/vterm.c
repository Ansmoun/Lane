#include "lane/vterm.h"

#include <stdlib.h>
#include <string.h>

struct lane_term {
    VTerm *vt;
    VTermScreen *vts;
    int cols, rows;
    VTermScreenCell *cells;
    int damage_rows;
};

static int lane_term_on_damage(VTermRect rect, void *user)
{
    lane_term *t = user;
    if (rect.end_row > t->damage_rows) t->damage_rows = rect.end_row;
    return 1;
}

static int lane_term_on_movecursor(VTermPos pos, VTermPos oldpos, int visible, void *user)
{
    (void)pos;
    (void)oldpos;
    (void)visible;
    (void)user;
    return 0;
}

static int lane_term_on_settermprop(VTermProp prop, VTermValue *val, void *user)
{
    (void)prop;
    (void)val;
    (void)user;
    return 1;
}

static int lane_term_on_bell(void *user)
{
    (void)user;
    return 0;
}

static int lane_term_on_resize(int rows, int cols, void *user)
{
    (void)rows;
    (void)cols;
    (void)user;
    return 1;
}

static VTermScreenCallbacks lane_term_cbs = {
    .damage = lane_term_on_damage,
    .movecursor = lane_term_on_movecursor,
    .settermprop = lane_term_on_settermprop,
    .bell = lane_term_on_bell,
    .resize = lane_term_on_resize,
    .sb_pushline = NULL,
    .sb_popline = NULL,
};

lane_term *lane_term_new(int cols, int rows)
{
    if (cols <= 0 || rows <= 0) return NULL;
    lane_term *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->cols = cols;
    t->rows = rows;
    t->vt = vterm_new(rows, cols);
    if (!t->vt) {
        free(t);
        return NULL;
    }
    vterm_set_utf8(t->vt, 1);
    t->vts = vterm_obtain_screen(t->vt);
    vterm_screen_set_callbacks(t->vts, &lane_term_cbs, t);
    vterm_screen_reset(t->vts, 1);
    t->cells = calloc((size_t)cols, sizeof(VTermScreenCell));
    if (!t->cells) {
        vterm_free(t->vt);
        free(t);
        return NULL;
    }
    t->damage_rows = 0;
    return t;
}

void lane_term_free(lane_term *t)
{
    if (!t) return;
    free(t->cells);
    vterm_free(t->vt);
    free(t);
}

VTermScreen *lane_term_screen(lane_term *t)
{
    return t->vts;
}

void lane_term_input(lane_term *t, const char *bytes, size_t n)
{
    vterm_input_write(t->vt, bytes, n);
}

size_t lane_term_output(lane_term *t, char *buf, size_t cap)
{
    return vterm_output_read(t->vt, buf, cap);
}

void lane_term_resize(lane_term *t, int cols, int rows)
{
    if (cols <= 0 || rows <= 0) return;
    vterm_set_size(t->vt, rows, cols);
    VTermScreenCell *nc = realloc(t->cells, (size_t)cols * sizeof(VTermScreenCell));
    if (nc) t->cells = nc;
    t->cols = cols;
    t->rows = rows;
    vterm_screen_flush_damage(t->vts);
}

int lane_term_screen_cell_text(lane_term *t, int row, int col, char *out, size_t cap)
{
    if (row < 0 || col < 0 || row >= t->rows || col >= t->cols) return -1;
    if (!vterm_screen_get_cell(t->vts, (VTermPos){ .row = row, .col = col }, t->cells + col))
        return -1;
    size_t o = 0;
    for (int i = 0; i < VTERM_MAX_CHARS_PER_CELL; i++) {
        uint32_t c = (t->cells + col)->chars[i];
        if (!c) break;
        if (o + 4 >= cap) break;
        if (c < 0x80) {
            out[o++] = (char)c;
        } else if (c < 0x800) {
            out[o++] = (char)(0xC0 | (c >> 6));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out[o++] = (char)(0xE0 | (c >> 12));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[o++] = (char)(0xF0 | (c >> 18));
            out[o++] = (char)(0x80 | ((c >> 12) & 0x3F));
            out[o++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[o++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[o] = '\0';
    return (int)o;
}

int lane_term_screen_rows(lane_term *t)
{
    return t->rows;
}

int lane_term_screen_cols(lane_term *t)
{
    return t->cols;
}

int lane_term_damage_rows(lane_term *t)
{
    return t->damage_rows;
}
