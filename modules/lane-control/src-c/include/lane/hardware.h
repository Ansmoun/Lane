#ifndef LANE_HARDWARE_H
#define LANE_HARDWARE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* hardware de sesión para lane-control (B8 + B9): pantallas vía
 * xrandr y layout de teclado vía setxkbmap. El parseo es puro y
 * testeable; los apply son fork/exec protegidos (si el binario no
 * está, devuelven -1 sin romper la UI). */

/* ---------- teclado (B9) ---------- */

#define LANE_KBD_MAX 8

typedef struct {
    char layouts[LANE_KBD_MAX][32];
    char variant[64];
    char model[64];
    char options[128];
    int n;
    int current; /* -1 si se desconoce */
} lane_kbd_state;

/* Parsea la salida de `setxkbmap -query`. 0 = ok. */
int lane_kbd_parse_query(const char *out, lane_kbd_state *st);

/* Consulta el layout actual ejecutando setxkbmap -query.
 * 0 = ok; -1 si no hay display o el binario falta. */
int lane_kbd_query(lane_kbd_state *st);

/* Comando para fijar el layout idx del estado: escribe en out
 * "setxkbmap -layout ..." (solo la parte de argumentos tras el
 * binario no: out incluye "setxkbmap"). Devuelve 0 u -1. */
int lane_kbd_switch_cmd(const lane_kbd_state *st, int idx, char *out,
                        size_t cap);

/* Aplica el layout idx (fork/exec setxkbmap) y actualiza st->current. */
int lane_kbd_apply(lane_kbd_state *st, int idx);

/* Índice del layout activo buscando en la lista; -1 si no está. */
int lane_kbd_index_of(const lane_kbd_state *st, const char *layout);

/* ---------- pantallas (B8) ---------- */

#define LANE_MODES_MAX 24

typedef struct {
    int w, h;
    char rate[16];
    int current; /* modo en uso (*) */
    int preferred; /* preferido (+) */
} lane_screen_mode;

/* Parsea la salida de `xrandr` (sin argumentos) extrayendo los modos
 * del output dado. Devuelve el número de modos (0 si no está). */
int lane_screens_modes_parse(const char *xrandr_out, const char *output,
                             lane_screen_mode *out, int max);

/* "xrandr --output NAME --mode WxH" (out incluye el binario). */
int lane_xrandr_mode_cmd(const char *output, int w, int h, char *out,
                         size_t cap);

/* "xrandr --output NAME --rotate ROT" (normal|left|right|inverted). */
int lane_xrandr_rotate_cmd(const char *output, const char *rot, char *out,
                           size_t cap);

/* Coloca dos outputs: A en (ax,ay) y B relativo a la derecha de A. */
int lane_xrandr_pair_cmd(const char *out_a, int ax, int ay, int aw,
                         const char *out_b, char *cmd, size_t cap);

/* Ejecuta un comando xrandr ya construido (fork/exec, sin shell). */
int lane_xrandr_apply(const char *cmd);

#ifdef __cplusplus
}
#endif

#endif
