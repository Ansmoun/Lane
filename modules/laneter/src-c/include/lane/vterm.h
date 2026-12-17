#ifndef LANE_VTERM_H
#define LANE_VTERM_H

#include <vterm.h>
#include <stddef.h>

typedef struct lane_term lane_term;

lane_term *lane_term_new(int cols, int rows);
void lane_term_free(lane_term *t);
VTermScreen *lane_term_screen(lane_term *t);
void lane_term_input(lane_term *t, const char *bytes, size_t n);
size_t lane_term_output(lane_term *t, char *buf, size_t cap);
void lane_term_resize(lane_term *t, int cols, int rows);
int lane_term_screen_cell_text(lane_term *t, int row, int col, char *out, size_t cap);
int lane_term_screen_rows(lane_term *t);
int lane_term_screen_cols(lane_term *t);
int lane_term_damage_rows(lane_term *t);
void lane_term_clear_damage(lane_term *t);
int lane_term_screen_row_text(lane_term *t, int row, char *out, size_t cap);
void lane_term_cursor(lane_term *t, int *row, int *col);
int lane_term_cursor_visible(lane_term *t);

#endif
