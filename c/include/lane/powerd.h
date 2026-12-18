#ifndef LANE_POWERD_H
#define LANE_POWERD_H

#include "lane/dbus.h"

/* lane/powerd — núcleo del daemon de energía (B3).
 *
 * Monitoriza batería/tapa/brillo por /sys y /proc (paths inyectables
 * para tests) y ejecuta acciones contra elogind (org.freedesktop.login1)
 * por lane/dbus. El OSD (B7) vive en lane/osd sobre LaneTK.
 */

typedef struct {
    const char *power_supply_dir;   /* NULL → /sys/class/power_supply */
    const char *lid_dir;            /* NULL → /proc/acpi/button/lid */
    const char *backlight_dir;      /* NULL → /sys/class/backlight */
    const char *backlight_name;     /* NULL → primer subdir */
    int poll_ms;                    /* 0 → 2000 */
    int low_pct;                    /* 0 → 15 */
    char low_action[16];            /* "suspend" | "none" (0 → suspend) */
    char lid_action[16];            /* "suspend" | "ignore" (0 → suspend) */
} lane_powerd_cfg;

typedef struct lane_powerd lane_powerd;

/* Lecturas puras (sin estado). Devuelven 0 OK, -1 sin datos. */
int lane_powerd_battery(const char *dir, int *pct, int *charging);
int lane_powerd_lid_closed(const char *dir);
int lane_powerd_brightness_get(const char *dir, const char *name, int *pct);

/* Brillo: elogind SetBrightness (bus != NULL) y fallback write directo
 * a /sys cuando bus == NULL (o elogind falla). pct 0..100. */
int lane_powerd_brightness_set(lane_dbus *bus, const char *dir,
                               const char *name, int pct);

/* Acciones elogind. Devuelven 0 OK. */
int lane_powerd_suspend(lane_dbus *bus);
int lane_powerd_poweroff(lane_dbus *bus);
int lane_powerd_reboot(lane_dbus *bus);

lane_powerd *lane_powerd_new(lane_dbus *bus, const lane_powerd_cfg *cfg);
void lane_powerd_free(lane_powerd *p);

/* Una vuelta del daemon: relee batería/tapa y dispara las acciones
 * configuradas (una vez por condición; el latch se resetea cuando la
 * condición desaparece o, para la tapa, al abrirla). Devuelve 0 OK,
 * -1 error de lectura. out_flags (puede ser NULL): bit0 suspendió,
 * bit1 acción de batería, bit2 acción de tapa. */
int lane_powerd_tick(lane_powerd *p, unsigned *out_flags);

#define LANE_POWERD_F_SUSPEND 1u
#define LANE_POWERD_F_BATTERY 2u
#define LANE_POWERD_F_LID     4u

/* Señal PrepareForSleep recibida (1 = entrando a sleep). */
int lane_powerd_drain(lane_powerd *p, int timeout_ms, int *sleeping);

#endif
