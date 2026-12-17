#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "lane/conf.h"
#include "lane/gen.h"
#include "lane/strbuf.h"

static void write_out(const char *name, lane_strbuf *out)
{
    if (out->len) {
        printf("%s", lane_sb_cstr(out));
    } else {
        fprintf(stderr, "lane-gen: %s vacío\n", name);
        exit(1);
    }
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "uso: lane-gen <config.toml> <tint2|rofi|dunst|xfe>\n");
        return 2;
    }
    lane_conf cf;
    if (lane_conf_load(&cf, argv[1]) != 0) {
        fprintf(stderr, "lane-gen: config inválida %s\n", argv[1]);
        return 1;
    }
    lane_strbuf out = {0};
    lane_sb_init(&out);
    int r = 0;
    if (!strcmp(argv[2], "tint2")) r = lane_gen_tint2(&cf, &out);
    else if (!strcmp(argv[2], "rofi")) r = lane_gen_rofi(&cf, &out);
    else if (!strcmp(argv[2], "dunst")) r = lane_gen_dunst(&cf, &out);
    else if (!strcmp(argv[2], "xfe")) r = lane_gen_xfe(&cf, &out);
    else {
        fprintf(stderr, "lane-gen: destino desconocido %s\n", argv[2]);
        r = -1;
    }
    lane_conf_free(&cf);
    if (r != 0) return 1;
    write_out(argv[2], &out);
    lane_sb_free(&out);
    return 0;
}
