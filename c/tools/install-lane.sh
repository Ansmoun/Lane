#!/bin/sh
# install-lane.sh — instalador completo de LANE-C para Void Linux.
#
#   1) purga del viejo Lane (Lua): /opt/lane, /opt/lanetk,
#      /opt/lane-<módulo>, xsessions LANE.desktop/LANE-LUA.desktop y
#      procesos Lua de sesión. NO toca tus repos en ~/proyectos.
#   2) instala los paquetes que falten (nombres exactos de Void).
#   3) construye c/ y todos los módulos src-c.
#   4) instala binarios en /opt/lane/bin, /opt/laneter/bin y
#      /opt/lane-<módulo>/bin.
#   5) configura: /etc/lane/lane.toml, /etc/lane/autostart.sh (equi-
#      valente del viejo autostart.lua), /etc/lane/sxhkdrc y los
#      generados por lane-gen (tint2rc, rofi.rasi, dunstrc, xfe).
#   6) sesión en el login manager: LANE-C.desktop.
#
# Uso:
#   sudo c/tools/install-lane.sh [-y] [--resume|--fresh]
#
#     -y       sin confirmaciones (instala lo que falte sin preguntar)
#     --resume reanuda una instalación interrumpida; sin estado, omite la purga
#     --fresh  descarta el estado y vuelve a empezar desde la purga
#
# Si una ejecución se interrumpe, el siguiente inicio retoma la etapa fallida.
# Rollback: este instalador BORRA la sesión Lua (LANE.desktop y
# LANE-LUA.desktop). Si querés conservar el rollback, copiá
# /usr/share/xsessions/LANE.desktop a un backup antes de correrlo.

set -eu

SELF_DIR="$(cd "$(dirname "$0")" && pwd)"
LANE_ROOT="$(cd "$SELF_DIR/../.." && pwd)"
ASSUME_YES=0
RESUME=0
FRESH=0
while [ "$#" -gt 0 ]; do
    case "$1" in
        -y) ASSUME_YES=1 ;;
        --resume) RESUME=1 ;;
        --fresh) FRESH=1 ;;
        *) printf 'opción desconocida: %s\n' "$1" >&2; exit 2 ;;
    esac
    shift
done

PREFIX=/opt/lane
ETC=/etc/lane
SESSIONS=/usr/share/xsessions

msg()  { printf '==> %s\n' "$*"; }
ok()   { printf '    OK\t%s\n' "$*"; }
fail() { printf '    FALLO\t%s\n' "$*"; }
warn() { printf '    AVISO\t%s\n' "$*"; }

confirm() {
    [ "$ASSUME_YES" = 1 ] && return 0
    printf '==> %s [y/N] ' "$*"
    read -r ans
    case "$ans" in y|Y|yes|YES) return 0 ;; *) echo "Cancelado."; exit 0 ;; esac
}

real_home() {
    if [ -n "${SUDO_USER:-}" ]; then
        getent passwd "$SUDO_USER" | cut -d: -f6
    else
        printf '%s' "$HOME"
    fi
}

[ "$(id -u)" -eq 0 ] || { msg "necesita root (sudo)"; exit 1; }
if [ ! -f /etc/os-release ] || ! grep -qi '^ID="*void"*' /etc/os-release; then
    msg "esto está pensado para Void Linux; continúo bajo tu responsabilidad"
    confirm "¿Seguir igualmente?"
fi

RHOME="$(real_home)"

LANETK_C_DIR=${LANETK_C_DIR:-}
if [ -z "$LANETK_C_DIR" ]; then
    for candidate in "$LANE_ROOT/../LaneTK/src-c" "$LANE_ROOT/../lanetk/src-c" \
                     "$LANE_ROOT/LaneTK/src-c" "$LANE_ROOT/lanetk/src-c"; do
        if [ -d "$candidate" ]; then
            LANETK_C_DIR=$candidate
            break
        fi
    done
fi
if [ -z "$LANETK_C_DIR" ] || [ ! -d "$LANETK_C_DIR" ]; then
    msg "LANETK_C_DIR no apunta a un src-c de LaneTK"
    msg "defínelo con: export LANETK_C_DIR=/ruta/absoluta/LaneTK/src-c"
    exit 1
fi
export LANETK_C_DIR

STATE_DIR=/var/lib/lane-install
STATE_FILE=$STATE_DIR/state
mkdir -p "$STATE_DIR"
chmod 700 "$STATE_DIR"

STAGE=purge
if [ "$FRESH" = 1 ]; then
    RESUME=0
    rm -f "$STATE_FILE"
elif [ -f "$STATE_FILE" ]; then
    SAVED_ROOT=$(sed -n 's/^root=//p' "$STATE_FILE" | head -n 1)
    SAVED_STAGE=$(sed -n 's/^stage=//p' "$STATE_FILE" | head -n 1)
    if [ "$SAVED_ROOT" = "$LANE_ROOT" ]; then
        STAGE=$SAVED_STAGE
    else
        warn "hay un estado de otra instalación; empezaré de nuevo"
        rm -f "$STATE_FILE"
    fi
fi
case "$STAGE" in
    purge|packages|build|install|config|session) ;;
    *) STAGE=purge ;;
esac
if [ "$RESUME" = 1 ] && [ ! -f "$STATE_FILE" ]; then
    STAGE=packages
fi

set_stage() {
    printf 'root=%s\nstage=%s\n' "$LANE_ROOT" "$1" > "$STATE_FILE"
}
stage_done() {
    STAGE=$1
    set_stage "$STAGE"
}
set_stage "$STAGE"
if [ "$STAGE" != purge ]; then
    msg "reanudando desde la etapa: $STAGE"
fi

# ------------------------------------------------------------------
if [ "$STAGE" = purge ]; then
msg "1) purga del viejo Lane (Lua)"

# procesos de la vieja sesión (se reemplazan por los C; matarlos
# evita que un tint2/dunst viejo se mezcle con el nuevo).
pkill -f '/opt/lane/|/opt/lane-|/opt/lanetk' 2>/dev/null || true
sleep 1

# árboles instalados del viejo Lane y de los módulos Lua.
# NOTA: los repos fuente (~/proyectos/lane, ~/proyectos/lanetk) NO se
# tocan: son código tuyo, no instalación.
for d in /opt/lane /opt/lanetk /opt/lane-*; do
    [ -e "$d" ] || continue
    rm -rf "$d"
    ok "eliminado $d"
done

# sesiones viejas del login manager (Lua y el alias de rollback).
for f in "$SESSIONS/LANE.desktop" "$SESSIONS/LANE-LUA.desktop" \
         "$RHOME/.local/share/xsessions/LANE.desktop" \
         "$RHOME/.local/share/xsessions/LANE-LUA.desktop"; do
    [ -e "$f" ] && { rm -f "$f"; ok "eliminado $f"; }
done

# logs / pids de la vieja sesión.
rm -f /tmp/laned.pid /tmp/lane-*.log /tmp/lanetk-*.log 2>/dev/null || true
ok "purga completa (sin tocar los repos fuente)"
    stage_done packages
fi

# ------------------------------------------------------------------
if [ "$STAGE" = packages ]; then
msg "2) paquetes Void (se instalan solo los que falten)"

BUILD_PKGS="base-devel pango-devel cairo-devel libxcb-devel \
xcb-util-wm-devel libxkbcommon-devel libvterm-devel libresvg-devel \
libsanitizer-devel"
ADOPT_PKGS="tint2 rofi dunst xfe maim slop sxhkd feh picom ffmpeg"
SESSION_PKGS="elogind dbus xrandr setxkbmap xset xclip xdg-utils \
brightnessctl alsa-utils noto-fonts-ttf dejavu-fonts-ttf void-artwork"
WM_PKGS="icewm bspwm openbox"

if ! command -v xbps-install >/dev/null 2>&1; then
    fail "xbps-install no está (¿esto es Void?)"
    exit 1
fi
xbps-install -S >/dev/null 2>&1 || warn "xbps-install -S reportó algo; sigo"

MISSING=""
check_pkgs() {
    _label=$1; _pkgs=$2; _required=$3
    _miss=""
    for p in $_pkgs; do
        if xbps-query "$p" >/dev/null 2>&1; then
            ok "$p"
        else
            _miss="$_miss $p"
            if [ "$_required" = 1 ]; then fail "$p (obligatorio)"; else warn "$p (opcional)"; fi
        fi
    done
    if [ -n "$_miss" ]; then
        if [ "$_required" = 1 ]; then
            MISSING="$MISSING $_miss"
        elif [ "$ASSUME_YES" = 1 ]; then
            MISSING="$MISSING $_miss"
        else
            confirm "¿instalar los opcionales de $_label?($_miss)" && MISSING="$MISSING $_miss"
        fi
    fi
}

check_pkgs "build" "$BUILD_PKGS" 1
check_pkgs "adoptados" "$ADOPT_PKGS" 1
check_pkgs "sesión" "$SESSION_PKGS" 1
check_pkgs "gestores de ventanas" "$WM_PKGS" 0

if [ -n "$MISSING" ]; then
    confirm "Instalar:$MISSING"
    xbps-install -Sy $MISSING || { fail "xbps-install"; exit 1; }
    ok "paquetes instalados"
fi

# servidor X: una sesión gráfica lo necesita. Si ya tenés X andando
# (casi seguro, venís del Lane viejo) esto no hace nada.
if [ -z "${DISPLAY:-}" ] && ! command -v Xorg >/dev/null 2>&1; then
    confirm "No hay Xorg instalado. ¿Instalar xorg-minimal + xinit?"
    xbps-install -Sy xorg-minimal xinit || warn "instalá X a mano"
fi
    stage_done build
fi

# ------------------------------------------------------------------
if [ "$STAGE" = build ]; then
msg "3) build (c/ + módulos src-c)"

BUILD_DIRS="c modules/laneter/src-c modules/lane-edit/src-c \
modules/lane-imageview/src-c modules/lane-video/src-c \
modules/lane-media/src-c modules/lane-music/src-c \
modules/lane-control/src-c"

for d in $BUILD_DIRS; do
    make -C "$LANE_ROOT/$d" all \
        LANETK_C_DIR="$LANETK_C_DIR" \
        CORE_DIR="$LANE_ROOT/c" \
        VIDEO_C_DIR="$LANE_ROOT/modules/lane-video/src-c" \
        || { fail "build $d"; exit 1; }
    ok "build $d"
done
    stage_done install
fi

# ------------------------------------------------------------------
if [ "$STAGE" = install ]; then
msg "4) instalación de binarios"

mkdir -p "$PREFIX/bin" "$ETC"
for b in laned lane-gen lane-powerd lane-polkit-agent lane-desktop \
         lane-clipd; do
    install -m 755 "$LANE_ROOT/c/build/$b" "$PREFIX/bin/$b"
    ok "$PREFIX/bin/$b"
done
install -m 755 "$SELF_DIR/xfe-config.sh" "$PREFIX/bin/lane-xfe-config"
install -m 755 "$SELF_DIR/lane-session-c" "$PREFIX/bin/lane-session-c"
ok "$PREFIX/bin/lane-session-c"

install -d -m 755 /opt/laneter/bin
install -m 755 "$LANE_ROOT/modules/laneter/src-c/build/laneter" \
    /opt/laneter/bin/laneter
ok "/opt/laneter/bin/laneter"

for mod in lane-edit lane-imageview lane-video lane-media lane-music \
           lane-control; do
    install -d -m 755 "/opt/$mod/bin"
    install -m 755 "$LANE_ROOT/modules/$mod/src-c/build/$mod" \
        "/opt/$mod/bin/$mod"
    ok "/opt/$mod/bin/$mod"
done
    stage_done config
fi

# ------------------------------------------------------------------
if [ "$STAGE" = config ]; then
msg "5) configuración"

# lane.toml — configuración única (no se pisa si ya existe).
if [ ! -f "$ETC/lane.toml" ] && [ ! -f "$RHOME/.config/lane/lane.toml" ]; then
    install -m 644 "$SELF_DIR/lane.toml.example" "$ETC/lane.toml"
    ok "$ETC/lane.toml (ejemplo)"
else
    ok "$ETC/lane.toml ya existe (no se toca)"
fi

# autostart.sh — el autostart como el del viejo Lane.
install -d -m 755 "$RHOME/.config/lane"
if [ ! -f "$ETC/autostart.sh" ]; then
    install -m 755 "$SELF_DIR/autostart.sh" "$ETC/autostart.sh"
    ok "$ETC/autostart.sh (equivalente de autostart.lua)"
else
    ok "$ETC/autostart.sh ya existe (no se toca)"
fi

# sxhkdrc — atajos (solo si no existe: tus ediciones se respetan).
if [ ! -f "$ETC/sxhkdrc" ]; then
    install -m 644 "$SELF_DIR/sxhkdrc.in" "$ETC/sxhkdrc"
    ok "$ETC/sxhkdrc"
else
    ok "$ETC/sxhkdrc ya existe (no se toca)"
fi

# generados: tint2rc, rofi.rasi, dunstrc, xfe desde lane.toml.
CONF="$ETC/lane.toml"
[ -f "$CONF" ] || CONF="$RHOME/.config/lane/lane.toml"
GEN_DIR="$RHOME/.config/lane"
mkdir -p "$GEN_DIR" "$RHOME/Desktop" "$RHOME/Pictures"
"$PREFIX/bin/lane-gen" "$CONF" all "$GEN_DIR" || { fail "lane-gen"; exit 1; }
if [ -f "$GEN_DIR/xfe" ]; then
    "$PREFIX/bin/lane-xfe-config" "$GEN_DIR/xfe" "$RHOME/.config/xfe/xferc"
fi
ok "$GEN_DIR/{tint2rc,rofi.rasi,dunstrc,xfe} -> $RHOME/.config/xfe/xferc"
chown -R "${SUDO_USER:-root}:" "$GEN_DIR" "$RHOME/.config/xfe" 2>/dev/null || true
    stage_done session
fi

# ------------------------------------------------------------------
if [ "$STAGE" = session ]; then
msg "6) sesión en el login manager"

install -d -m 755 "$SESSIONS"
sed "s|@LANE_SESSION_C@|$PREFIX/bin/lane-session-c|" \
    "$SELF_DIR/LANE-C.desktop.in" > "$SESSIONS/LANE-C.desktop"
chmod 0644 "$SESSIONS/LANE-C.desktop"
ok "$SESSIONS/LANE-C.desktop"
rm -f "$STATE_FILE"
fi

# ------------------------------------------------------------------
msg "LANE-C instalado."
echo "    - elegí la sesión LANE-C en tu login manager (o startx con"
echo "      exec /opt/lane/bin/lane-session-c en ~/.xinitrc)."
echo "    - autostart: /etc/lane/autostart.sh (override por usuario:"
echo "      ~/.config/lane/autostart.sh)."
echo "    - atajos: /etc/lane/sxhkdrc."
echo "    - config única: /etc/lane/lane.toml (la edita lane-control)."
