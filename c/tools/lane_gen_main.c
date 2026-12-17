#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static int write_file(const char *dir, const char *name, lane_strbuf *out)
{
    char path[1024];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path)
        return -1;
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "lane-gen: no pude escribir %s\n", path);
        return -1;
    }
    if (out->len && fwrite(lane_sb_cstr(out), 1, out->len, f) != out->len) {
        fclose(f);
        return -1;
    }
    fclose(f);
    return 0;
}

static int gen_one(const char *dest, const lane_conf *cf, lane_strbuf *out)
{
    lane_sb_reset(out);
    if (!strcmp(dest, "tint2")) return lane_gen_tint2(cf, out);
    if (!strcmp(dest, "rofi")) return lane_gen_rofi(cf, out);
    if (!strcmp(dest, "dunst")) return lane_gen_dunst(cf, out);
    if (!strcmp(dest, "xfe")) return lane_gen_xfe(cf, out);
    fprintf(stderr, "lane-gen: destino desconocido %s\n", dest);
    return -1;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "uso: lane-gen <config.toml> <tint2|rofi|dunst|xfe|all> "
                        "[<dir-de-salida para all>]\n");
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

    if (!strcmp(argv[2], "all")) {
        if (argc < 3) {
            fprintf(stderr, "lane-gen: all requiere <dir-de-salida>\n");
            lane_conf_free(&cf);
            lane_sb_free(&out);
            return 2;
        }
        static const struct { const char *dest, *file; } ALL[] = {
            { "tint2", "tint2rc" },
            { "rofi", "rofi.rasi" },
            { "dunst", "dunstrc" },
            { "xfe", "xfe" },
        };
        for (size_t i = 0; i < sizeof ALL / sizeof ALL[0]; i++) {
            if (gen_one(ALL[i].dest, &cf, &out) != 0 ||
                write_file(argv[3], ALL[i].file, &out) != 0) {
                r = -1;
                break;
            }
            printf("lane-gen: %s/%s\n", argv[3], ALL[i].file);
        }
    } else {
        if (gen_one(argv[2], &cf, &out) == 0)
            write_out(argv[2], &out);
        else
            r = -1;
    }

    lane_conf_free(&cf);
    lane_sb_free(&out);
    return r == 0 ? 0 : 1;
}
