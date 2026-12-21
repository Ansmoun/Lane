#!/bin/sh
# Instalador del port C de LANE (Void Linux, sin systemd).
#
# SUPERSEDED por tools/install-lane.sh: ese purga el viejo Lane Lua,
# instala los paquetes Void que falten, configura autostart.sh/sxhkdrc
# y deja la sesión LANE-C. Este script queda por historia.
#
# Etapas:
#   1) dependencias de build y runtime (reporta, no instala sin -y)
#   2) paquetes adoptados (manifest pinned: c/tools/adoptados-manifest.txt)
#   3) build de c/ y de los módulos src-c (rápido; si ya hay binarios,
#      se reusan)
#   4) instalación en /opt/lane/bin y /opt/lane-<modulo>/bin
#   5) lane-gen: tint2rc, rasi de rofi, dunstrc y config XFE desde
#      /etc/lane/lane.toml (una sola fuente: requisito rey)
#   6) sesión xsessions: LANE-C (port C) y LANE-LUA (rollback congelado)
#
# Rollback: elegir "LANE-LUA" en el login manager vuelve a la sesión Lua
# congelada intacta; nada de la sesión Lua se toca aquí.

set -eu

SELF_DIR="$(cd "$(dirname "$0")" && pwd)"
LANE_ROOT="$(cd "$SELF_DIR/.." && pwd)"
ASSUME_YES=0
[ "${1:-}" = "-y" ] && ASSUME_YES=1

msg()  { printf '==> %s\n' "$*"; }
ok()   { printf '    OK\t%s\n' "$*"; }
fail() { printf '    FALLO\t%s\n' "$*"; }

PREFIX=/opt/lane
ETC=/etc/lane
SESSIONS=/usr/share/xsessions

BUILD_DIRS="c modules/laneter/src-c modules/lane-edit/src-c \
modules/lane-imageview/src-c modules/lane-video/src-c \
modules/lane-media/src-c modules/lane-music/src-c \
modules/lane-control/src-c"

DEPS="cc make pkg-config"
DEPS_PKGS="base-devel"
PC_DEPS="pangocairo xcb xkbcommon"

msg "LANE-C — instalación en $PREFIX"

msg "1) dependencias de build"
MISSING=""
for d in $DEPS; do
    command -v "$d" >/dev/null 2>&1 && ok "$d" || { fail "$d"; MISSING="$MISSING $d"; }
done
for p in $PC_DEPS; do
    pkg-config --exists "$p" 2>/dev/null && ok "pkg-config:$p" || {
        fail "pkg-config:$p"; MISSING="$MISSING pkg-config:$p"; }
done
command -v xbps-install >/dev/null 2>&1 || {
    fail "xbps-install (esto es para Void Linux)"; MISSING="$MISSING xbps"; }

if [ -n "$MISSING" ]; then
    msg "faltan dependencias:$MISSING"
    msg "en Void: sudo xbps-install -S $DEPS_PKGS pango-devel cairo-devel \\
        libxcb-devel libxkbcommon-devel"
    exit 1
fi

msg "2) paquetes adoptados (manifest pinned)"
MANIFEST="$SELF_DIR/adoptados-manifest.txt"
ADOPT_MISSING=""
while IFS='|' read -r pkg desc; do
    case "$pkg" in ''|\#*) continue;; esac
    if xbps-query "$pkg" >/dev/null 2>&1; then
        ok "$pkg"
    else
        fail "$pkg ($desc)"
        ADOPT_MISSING="$ADOPT_MISSING $pkg"
    fi
done < "$MANIFEST"
if [ -n "$ADOPT_MISSING" ]; then
    msg "faltan adoptados:$ADOPT_MISSING"
    if [ "$ASSUME_YES" = 1 ]; then
        sudo xbps-install -Sy $ADOPT_MISSING
    else
        msg "instalalos con: sudo xbps-install -S$ADOPT_MISSING"
        msg "y volvé a correr este instalador"
    fi
fi

msg "3) build"
for d in $BUILD_DIRS; do
    if ! ( cd "$LANE_ROOT/$d" && make -s >/dev/null 2>&1 ); then
        ( cd "$LANE_ROOT/$d" && make )
        fail "build $d"
        exit 1
    fi
done
ok "binarios construidos"

msg "4) instalación"
sudo mkdir -p "$PREFIX/bin" "$ETC"
sudo install -m 755 "$LANE_ROOT/c/build/laned" "$PREFIX/bin/laned"
sudo install -m 755 "$LANE_ROOT/c/build/lane-gen" "$PREFIX/bin/lane-gen"
sudo install -m 755 "$LANE_ROOT/modules/laneter/src-c/build/laneter" \
    /opt/laneter/bin/laneter 2>/dev/null || {
    sudo mkdir -p /opt/laneter/bin
    sudo install -m 755 "$LANE_ROOT/modules/laneter/src-c/build/laneter" \
        /opt/laneter/bin/laneter
}
ok "laned, lane-gen, laneter, lane-control"

for mod in lane-edit lane-imageview lane-video lane-media lane-music \
    lane-control; do
    sudo mkdir -p "/opt/$mod/bin"
    sudo install -m 755 "$LANE_ROOT/modules/$mod/src-c/build/$mod" \
        "/opt/$mod/bin/$mod"
    ok "$mod"
done
sudo install -m 755 "$SELF_DIR/xfe-config.sh" "$PREFIX/bin/lane-xfe-config"
sudo install -m 755 "$SELF_DIR/lane-session-c" "$PREFIX/bin/lane-session-c"

# daemons de la brecha DE (DE-PARIDAD B2-B10)
for d in lane-powerd lane-polkit-agent lane-desktop lane-clipd; do
    if [ -f "$LANE_ROOT/c/build/$d" ]; then
        sudo install -m 755 "$LANE_ROOT/c/build/$d" "$PREFIX/bin/$d"
        ok "$d"
    else
        fail "$d (no se construyó)"
    fi
done

msg "5) lane-gen (config única → todas las apps)"
CONF="$ETC/lane.toml"
[ -f "$CONF" ] || CONF="$HOME/.config/lane/lane.toml"
GEN_DIR="$HOME/.config/lane"
sudo mkdir -p "$ETC"
if [ ! -f "$ETC/lane.toml" ] && [ ! -f "$HOME/.config/lane/lane.toml" ]; then
    sudo install -m 644 "$SELF_DIR/lane.toml.example" "$ETC/lane.toml"
    CONF="$ETC/lane.toml"
    ok "lane.toml ejemplo instalado en $ETC/lane.toml"
fi
mkdir -p "$GEN_DIR"
"$PREFIX/bin/lane-gen" "$CONF" all "$GEN_DIR" || {
    fail "lane-gen"; exit 1; }
if [ -f "$GEN_DIR/xfe" ]; then
    sudo "$PREFIX/bin/lane-xfe-config" "$GEN_DIR/xfe" "$HOME/.config/xfe/xferc"
    sudo chown -R "$(id -un):$(id -gn)" "$HOME/.config/xfe"
fi
ok "tint2rc, rofi.rasi, dunstrc y XFE en $GEN_DIR y ~/.config/xfe/xferc"

msg "6) sesiones del login manager"
sudo sed "s|@LANE_SESSION_C@|$PREFIX/bin/lane-session-c|g" \
    "$SELF_DIR/LANE-C.desktop.in" | sudo tee "$SESSIONS/LANE-C.desktop" \
    >/dev/null
ok "$SESSIONS/LANE-C.desktop (port C)"
if [ -x "$PREFIX/bin/lane-session" ]; then
    sudo sed "s|@LANE_SESSION_C@|$PREFIX/bin/lane-session|g" \
        "$SELF_DIR/LANE-C.desktop.in" | \
        sed 's|^Name=LANE-C|Name=LANE-LUA|' | \
        sudo tee "$SESSIONS/LANE-LUA.desktop" >/dev/null
    ok "$SESSIONS/LANE-LUA.desktop (rollback Lua congelado)"
else
    fail "no existe $PREFIX/bin/lane-session (sesión Lua no instalada)"
fi

msg "instalación completa."
msg "  sesión C:   LANE-C  → $PREFIX/bin/lane-session-c"
msg "  rollback:   LANE-LUA → sesión Lua congelada, intacta"
msg "  config rey: $CONF (lane-gen la propaga a barra/launcher/notif/XFE)"
