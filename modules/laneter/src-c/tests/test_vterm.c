#include "lane/vterm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int n_fail = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FALLA: %s (%s:%d)\n", #cond, __FILE__, __LINE__); n_fail++; } } while (0)

static char cell_at(lane_term *t, int row, int col)
{
    char buf[16];
    if (lane_term_screen_cell_text(t, row, col, buf, sizeof buf) <= 0) return ' ';
    return buf[0];
}

int main(void)
{
    lane_term *t = lane_term_new(80, 24);
    CHECK(t != NULL);
    CHECK(lane_term_screen_rows(t) == 24);
    CHECK(lane_term_screen_cols(t) == 80);
    CHECK(lane_term_new(0, 24) == NULL);
    CHECK(lane_term_new(80, -1) == NULL);

    lane_term_input(t, "hola lane", 9);
    char line[128] = {0};
    for (int c = 0; c < 9; c++) {
        char b[16];
        lane_term_screen_cell_text(t, 0, c, b, sizeof b);
        strncat(line, b, sizeof line - strlen(line) - 1);
    }
    CHECK(strcmp(line, "hola lane") == 0);
    CHECK(cell_at(t, 1, 0) == ' ');

    lane_term_input(t, "\r\nsegunda", 9);
    memset(line, 0, sizeof line);
    for (int c = 0; c < 7; c++) {
        char b[16];
        lane_term_screen_cell_text(t, 1, c, b, sizeof b);
        strncat(line, b, sizeof line - strlen(line) - 1);
    }
    CHECK(strcmp(line, "segunda") == 0);

    lane_term_input(t, "\033[2J\033[H", 8);
    CHECK(cell_at(t, 0, 0) == ' ');

    lane_term_input(t, "\033[31mrojo", 9);
    char b[16];
    lane_term_screen_cell_text(t, 0, 0, b, sizeof b);
    CHECK(strcmp(b, "r") == 0);

    size_t n = lane_term_output(t, (char[256]){0}, 256);
    (void)n;

    lane_term_resize(t, 40, 10);
    CHECK(lane_term_screen_cols(t) == 40);
    CHECK(lane_term_screen_rows(t) == 10);
    lane_term_resize(t, -1, 0);
    CHECK(lane_term_screen_cols(t) == 40);

    lane_term_free(t);
    lane_term_free(NULL);

    if (n_fail) {
        fprintf(stderr, "test_vterm: %d FALLAS\n", n_fail);
        return 1;
    }
    printf("test_vterm: TODO OK\n");
    return 0;
}
