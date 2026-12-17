#!/bin/sh
# install.sh: instala lane-notify en /opt/lane-notify/.
# Compatible con el instalador del monorepo: se llama como
#   LANE_MODULE_DIR=<modules/lane-notify> tools/install.sh ... -y
set -e

AUTO_YES=0
while [ $# -gt 0 ]; do
    case "$1" in
        -y|--yes) AUTO_YES=1 ;;
        -h|--help) sed -n '2,3p' "$0"; exit 0 ;;
        *) echo "Argumento desconocido: $1" >&2; exit 1 ;;
    esac
    shift
done

if [ -n "${SUDO_USER:-}" ]; then
    REAL_HOME=$(getent passwd "$SUDO_USER" | cut -d: -f6)
else
    REAL_HOME="$HOME"
fi

SRC="${LANE_MODULE_DIR:-${REAL_HOME}/proyectos/lane-notify}"
DST="${LANE_MODULE_DST:-/opt/lane-notify}"

if [ -z "${LANE_MODULE_DST:-}" ] && [ "$(id -u)" -ne 0 ]; then
    echo "install.sh: necesita root." >&2
    exit 1
fi
if [ ! -f "$SRC/notifyd.lua" ]; then
    echo "install.sh: no existe $SRC/notifyd.lua" >&2
    exit 1
fi
if [ -z "${LANE_MODULE_DST:-}" ] && [ ! -d "/opt/lanetk/src/lib" ]; then
    echo "install.sh: falta LaneTK en /opt/lanetk" >&2
    exit 1
fi

if [ -d "$DST" ] && [ "$AUTO_YES" -eq 0 ]; then
    printf "==> Se va a reemplazar $DST. Continuar? [y/N] "
    read -r ans
    case "$ans" in
        y|Y|yes|YES) ;;
        *) echo "Cancelado."; exit 0 ;;
    esac
fi

echo "==> lane-notify — instalación en $DST"
rm -rf "$DST"
mkdir -p "$DST"
tar -C "$SRC" \
    --exclude='./.git' \
    --exclude='*.bak' --exclude='*.bak-*' --exclude='*.bak.*' \
    --exclude='*.orig' --exclude='*.swp' --exclude='.DS_Store' \
    -cf - . | tar -C "$DST" -xf -

chmod -R a+rX,go-w "$DST"
chmod +x "$DST/run"
[ -f "$DST/tools/install.sh" ] && chmod +x "$DST/tools/install.sh"

echo "==> Verificando carga"
cd "$DST"
if ./run -e '
    require("src.notify.dbus")
    require("src.notify.service")
    require("src.notify.bubble")
    print("requires OK")
' 2>&1; then
    echo "    OK"
else
    echo "    FALLO" >&2
    if [ -z "${LANETK_DIR:-}" ] && [ -n "${LANE_MODULE_DST:-}" ]; then
        echo "    pista: en modo de prueba (LANE_MODULE_DST) define LANETK_DIR" >&2
        echo "    para que la verificacion resuelva las librerias de LaneTK." >&2
    fi
    exit 1
fi

echo
echo "==> Instalación completa."
echo "    lane-notify en $DST"
echo "    Ejecutar: $DST/run notifyd.lua  (requiere bus de sesión)"

# --- Service de activación D-Bus. Sin este archivo, notify-send activa
# cualquier service huérfano de una instalación satélite vieja apuntando
# a un camino muerto ("Process exited with status 1"). Este archivo
# REEMPLAZA al huérfano con el camino correcto. Solo en instalación
# real; en modo de prueba (LANE_MODULE_DST) no se toca el sistema.
if [ -z "${LANE_MODULE_DST:-}" ] && [ -f "$DST/tools/org.freedesktop.Notifications.service" ]; then
    SERVICES_DIR="/usr/share/dbus-1/services"
    mkdir -p "$SERVICES_DIR"
    sed "s|/opt/lane-notify|$DST|g" "$DST/tools/org.freedesktop.Notifications.service" \
        > "$SERVICES_DIR/org.freedesktop.Notifications.service"
    chmod 0644 "$SERVICES_DIR/org.freedesktop.Notifications.service"
    echo "    service D-Bus en $SERVICES_DIR/org.freedesktop.Notifications.service"
    echo "    (reemplaza cualquier service huérfano previo de org.freedesktop.Notifications)"
fi
