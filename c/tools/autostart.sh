#!/bin/sh
# autostart.sh — daemons que se inician con la sesión de LANE-C.
#
# Equivalente C del autostart.lua del viejo Lane: una lista editable.
#   * Cada entrada: lane_start NOMBRE [delay_ms] COMANDO...
#     La salida va a /tmp/lanetk-<nombre>.log (mismo convenio que
#     lane_autostart en C) para poder diagnosticar.
#   * Lo que antes era on-demand vía events.lua (launcher, captura,
#     logout) NO vive acá: sxhkd dispara los binarios directamente
#     (ver /etc/lane/sxhkdrc).
#   * Lo que necesita respawn/supervisión (wm, laneter, bar como
#     módulo) va en lane.toml [[modules]]: laned lo respawnea con
#     backoff. Este archivo es solo arranque simple.
#
# El instalador copia este archivo a /etc/lane/autostart.sh. Override
# por usuario: ~/.config/lane/autostart.sh (la sesión lo prefiere).

LANE=/opt/lane/bin

lane_start() {
    _name=$1
    _delay=$2
    shift 2
    ( sleep "$_delay" 2>/dev/null; "$@" > "/tmp/lanetk-$_name.log" 2>&1 ) &
}

# wallpaper — one-shot al boot (feh sustituye apps/wallpaper.lua).
lane_start wallpaper 0 \
    feh --bg-fill "${LANE_WALLPAPER:-/usr/share/void-artworks/void-background.png}"

# compositor (picom).
lane_start compositor 100 picom -b

# notificaciones (dunst sustituye a notifyd.lua).
lane_start notify 200 dunst -conf "$HOME/.config/lane/dunstrc"

# barra (tint2 sustituye a lane-bar + lane-tray).
lane_start bar 300 tint2 -c "$HOME/.config/lane/tint2rc"

# atajos de teclado (sxhkd sustituye al dispatcher events.lua).
lane_start keys 400 sxhkd -c /etc/lane/sxhkdrc

# ---- daemons propios (port C, DE-PARIDAD B2-B10) ----

# portapapeles con historial (log en ~/.cache/lane/clipboard.log).
lane_start clipd 500 "$LANE/lane-clipd"

# escritorio: iconos + menú del fondo.
lane_start desktop 600 "$LANE/lane-desktop" \
    --dir "${XDG_DESKTOP_DIR:-$HOME/Desktop}"

# energía: elogind, batería, brillo, OSD.
lane_start powerd 700 "$LANE/lane-powerd"

# agente PolicyKit (contraseñas para operaciones privilegiadas).
lane_start polkit 800 "$LANE/lane-polkit-agent"
