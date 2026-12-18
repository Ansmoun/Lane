# Lane — port a C (`c/`, `modules/laneter/src-c/`)

Port del núcleo y módulos a C11 puro (decisión admin 2026-12-17).
Sin systemd (Void Linux): la supervisión es de laned, la sesión arranca
vía xinit/xsessions.

## Núcleo (`c/`)

- `lane/toml` — parser TOML subconjunto (tablas, arrays de tablas,
  string/int/bool, comentarios) fail-soft.
- `lane/conf` — schema Lane (palette/session/modules), carga y
  serialización round-trip.
- `lane/gen` — lane-integrador: genera tint2rc, tema rasi de rofi,
  dunstrc y config de XFE desde la ÚNICA config Lane (requisito rey del
  admin: personalización centralizada).
- `lane/sampler` — batería/cpu/mem/red con paths inyectables (fixtures en
  test), markup pango para los widgets execp de tint2.
- `lane/supervise` + `laned` — supervisión de módulos con respawn y
  backoff exponencial (1s→30s), SIGTERM limpio.
- `lane/dbus` — cliente D-Bus mínimo a mano (auth EXTERNAL, calls,
  señales) sin libdbus ni libsystemd.
- `lane/powerd` — daemon de energía (B3): batería/tapa/brillo por
  /sys y /proc con paths inyectables, acciones elogind (Suspend,
  PowerOff, Reboot, SetBrightness), latch por condición y señal
  PrepareForSleep.
- Binarios: `laned` (supervisor de sesión), `lane-gen` (CLI del
  integrador), `lane-powerd` (daemon de energía).

## laneter (`modules/laneter/src-c/`)

libvterm enlazada C nativo + cells accesibles para el render Cairo
(decisión admin: herramientas de terminal + frontend Cairo propio,
scrollback propio). Smoke con PTY y shell real.

## Verificación

    make -C c test LANETK_C_DIR=<ruta>/LaneTK/src-c
    make -C modules/laneter/src-c test LANETK_C_DIR=<ruta>/LaneTK/src-c
