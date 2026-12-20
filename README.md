# LANE

**Layered Agnostic Native Environment.**

Entorno de escritorio para Linux. Consume la API pública de
[LaneTK](https://github.com/Ansmoun/LaneTK) (el toolkit gráfico en
LuaJIT + FFI) y provee lo que hace que un escritorio sea un
escritorio: wallpaper, panel de sistema, menú de logout, cliente de
screenshot, dispatcher de eventos, wrapper de sesión y autostart de
daemons.

La barra superior y el launcher de aplicaciones viven en
`modules/lane-bar` (monorepo desde 2026-12-13).

LANE no tiene dependencias de GTK, Qt, WebKit ni Electron. Corre
sobre X11 vía los bindings XCB de LaneTK.

---

## Índice

1. Arquitectura
2. Estructura del repositorio
3. Requisitos
4. Instalación
5. Uso
6. Configuración
7. Componentes
8. Documentación extendida

---

## 1. Arquitectura

LANE se apoya en LaneTK para todo lo que es infraestructura (XCB,
Cairo, Pango, event loop, widgets base, animaciones) y aporta:

- El dispatcher de eventos (`apps/events.lua`): singleton con socket
  UNIX que spawnea on-demand a screenshot y logout, y les manda
  `SIGUSR2` para toggle si ya están vivos.
- La gestión de wallpaper (multi-monitor, formatos arbitrarios).
- El menú de logout.
- El cliente de screenshot y grabación.
- El panel de inicio y la app de configuración.
- El wrapper de sesión y el autostart de daemons.

La barra y las apps del panel son módulos del monorepo (`modules/`):

- `lane-bar` — barra superior con estilos intercambiables y launcher
  embebido.
- `lane-files`, `lane-sysmon`, `lane-network`, `lane-disks`,
  `lane-procs`, `lane-search`, `lane-battery` — aplicaciones del panel.
- `lane-launcher`, `lane-search`, `laneter` — launcher, búsqueda y
  terminal.
- `lane-imageview`, `lane-video`, `lane-music`, `lane-edit` — visor de
  imágenes, reproductor de video y música, editor de texto.
- `lane-media` — base compartida de multimedia (controles, playlist y
  OSD comunes a los reproductores).
- `lane-control` — configuración del entorno (renderiza el schema de
  `lib.config`; edición por tipo con hot-reload).
- `lane-notify`, `lane-tray` — daemon de notificaciones XDG y bandeja
  XEmbed.

(LaneTK sigue siendo un repo aparte: es el toolkit compartido.)

LANE no conoce ni depende del gestor de ventanas. Arranca idéntico
con bspwm, i3, openbox, fluxbox o dwm.

---

## 2. Estructura del repositorio

    lane/
    |-- README.md              -- este archivo
    |-- LICENSE                -- GPL-3.0
    |-- run                    -- entry point. Resuelve LUA_PATH.
    |-- autostart.lua          -- daemons que arrancan con la sesion
    |-- apps/                  -- entry points de los daemons y apps
    |   |-- autostart.lua      -- lanza los daemons (lo invoca lane-session)
    |   |-- config.lua         -- app de configuracion VIEJA (deprecada;
    |   |                          el reemplazo es el modulo lane-control)
    |   |-- events.lua         -- dispatcher central (daemon)
    |   |-- inicio.lua         -- panel de inicio
    |   |-- logout.lua         -- menu de logout (daemon)
    |   |-- screenshot.lua     -- screenshot + grabacion (daemon)
    |   +-- wallpaper.lua      -- wallpaper (one-shot)
    |-- bin/
    |   +-- lane-session       -- wrapper de sesion (lo llama startx)
    |-- src/
    |   |-- autostart.lua      -- logica de spawn con espera de X
    |   |-- panel.lua          -- ventana con TabbedPanel
    |   |-- panelapp.lua       -- proceso con paneles on-demand
    |   |-- password_prompt.lua
    |   |-- timer.lua
    |   |-- wallpaper.lua      -- logica del wallpaper
    |   +-- tabs/              -- tabs del panel
    |       |-- inicio.lua, config.lua, notes.lua, screenshot.lua
    |-- tools/
    |   |-- install.sh         -- instalador
    |   |-- lane-events        -- cliente CLI del dispatcher
    |   +-- LANE.desktop       -- entrada para login managers
    |-- palettes/              -- paletas de colores
    |-- icons-png/             -- iconos en PNG (por tamano)
    |-- icons-src/             -- iconos fuente en SVG
    +-- modules/               -- modulo del monorepo (barra, apps, daemons);
                               --   cada uno con README, run, tests/ y
                               --   tools/install.sh propio

`run` resuelve LUA_PATH con dos raíces: `LANE/src` y `LaneTK`. Busca
LaneTK en este orden: `$LANETK_DIR`, `~/proyectos/lanetk`, o
`/opt/lanetk`.

---

## 3. Requisitos

- **LaneTK** instalado y accesible desde LUA_PATH.
- **LuaJIT**.
- **X11** con XCB, Cairo, Pango, xkbcommon.
- **ffmpeg** para el wallpaper y la grabación de video.
- **scrot** para las capturas de pantalla.
- **pactl** o **wpctl** para el sampler de volumen.
- **xrandr** y **xdpyinfo** (espera de display en el autostart).
- **socat** o **nc** para `tools/lane-events`.
- **módulos** instalados en `/opt/lane-*` (los instala el propio
  instalador; viven en `modules/` de este repo).
- **bspwm** o cualquier otro WM (no obligatorio).

---

## 4. Instalación

LANE es un repositorio de desarrollo. En producción se instala junto
con LaneTK en `/opt/`:

    cd ~/proyectos/lanetk && sudo tools/install.sh
    cd ~/proyectos/lane    && sudo tools/install.sh

El instalador de LANE copia el repo a `/opt/lane/`, instala el
`.desktop` en `/usr/share/xsessions/` y, salvo que se pase
`--no-modules`, instala los módulos del monorepo (`modules/`) en
`/opt/lane-*`.

Cada módulo trae además su propio instalador (`tools/install.sh`
dentro del módulo), que respeta `LANE_MODULE_DIR` (raíz del módulo)
y `LANE_MODULE_DST` (destino) para instalar o probar un módulo
sueltos sin el resto:

    cd modules/lane-notify
    LANE_MODULE_DIR=$PWD LANE_MODULE_DST=/tmp/dest-notify \
        bash tools/install.sh -y

---

## 5. Uso

Desde la raíz del repositorio:

    ./run apps/wallpaper.lua    -- wallpaper (one-shot)
    ./run apps/events.lua       -- dispatcher central (daemon)
    ./run apps/screenshot.lua   -- panel de captura y grabacion
    ./run apps/logout.lua       -- menu de logout
    ./run apps/inicio.lua       -- panel de inicio (one-shot)
    ./run apps/config.lua       -- config VIEJA, deprecada (usar lane-control)
    ./run apps/autostart.lua    -- lanza los daemons de autostart.lua

En una sesión completa, `bin/lane-session` aplica `xrandr`, ejecuta el
autostart (wallpaper, lane-bar, events, notify) y hace `exec` al WM.
La configuración del entorno es `lane-control` (instalada en
`/opt/lane-control`, con entrada `LANE Control` en el launcher y en
`/usr/share/applications`); la app vieja `apps/config.lua` queda solo
por compatibilidad y no recibe funcionalidad nueva.

El dispatcher se controla con `tools/lane-events`:

    lane-events toggle screenshot   -- panel de captura
    lane-events toggle logout       -- menu de logout
    lane-events wallpaper           -- re-aplicar wallpaper
    lane-events status              -- estado de los daemons
    lane-events ping | quit

La barra y el launcher se controlan con el CLI de lane-bar:

    /opt/lane-bar/bin/lane-bar toggle-launcher
    /opt/lane-bar/bin/lane-bar reload

Desarrollo de módulos: cada módulo de `modules/` corre desde su
propia raíz con su propio entry point y suite:

    cd modules/lane-control && ./run tests/spec_canvas.lua
    cd modules/lane-notify    && ./run tests/spec_bubble.lua

Atajos típicos (declarados en `sxhkdrc`):

    super + d           → /opt/lane-bar/bin/lane-bar toggle-launcher
    super + Print       → lane-events toggle screenshot
    super + shift + e   → lane-events toggle logout
    super + b           → /opt/lane-bar/bin/lane-bar reload

---

## 6. Configuración

La config compartida del entorno es UNA: la gestiona `lib.config`
(LaneTK) con la cadena de fallback
`$LANE_DESKTOP_CONFIG` → `~/.config/lane/desktop.lua` (generada por
`lane-control`) → default del sistema → DEFAULTS empotrados. Todo el
entorno (barra, launcher, módulos, daemons) consume la misma tabla y
reacciona en caliente (`config.watch`). Claves principales:

- **`bar.*`** (lane-bar): `enabled`, `position`, `height`, `margin`,
  `follow_cursor`, `monitor` y `widgets = { left = {...},
  center = {...}, right = {...} }`. Widgets disponibles: `start`,
  `prompt`, `tasklist`, `workspaces`, `clock`, `cpu`, `mem`, `gpu`,
  `temp`, `net`, `vol`, `bright`, `bat`. Si `widgets` no está
  definido, manda la lista del tema.
- **`theme.palette`**: nombre de paleta del catálogo `palettes/`
  (ver `palettes/README.md`). La aplica LaneTK (`theme.load`) con
  fallback al archivo legado `~/.config/lane/palette`.
- **`session.notifications.*`** (lane-notify): `default_timeout`,
  `width`, `margin`, `gap`, `max_visible` (ver el README del módulo).
- **`launcher.*`** (lane-bar): ancla y layout del launcher.

Config del núcleo fuera de esa tabla:

- **`autostart.lua`** (raíz): daemons a lanzar con la sesión.
- **`~/.config/lane/wm`**: WM a usar (`bspwm`, `i3`, ...). Lo lee
  `bin/lane-session`. El greeter lo persiste acá vía
  `/tmp/lane-wm-choice`.
- **`~/.config/lane/layout.lua`**: override del layout de la barra
  que edita la app de configuración. Sin él, manda el `layout.lua`
  de lane-bar.
- **`~/.config/lane/screenshot.conf`**: preferencias de grabación
  (calidad, preset de ffmpeg, CRF).

---

## 7. Componentes

**Dispatcher de eventos** (`apps/events.lua`):
Singleton con socket UNIX (`$XDG_RUNTIME_DIR/lane-events.sock`).
Si el proceso de una app está vivo le manda `SIGUSR2`; si no, lo
spawnea con `--toggle-on-start`. El launcher ya no vive acá: es parte
del daemon de lane-bar.

**Wallpaper** (`src/wallpaper.lua`):
Decodifica cualquier formato a BGRA del tamaño exacto de cada
monitor con `ffmpeg + lanczos`, y lo sube a un pixmap server-side.
Cero CPU por frame, cero Cairo en el camino de dibujo.

**Autostart** (`src/autostart.lua`):
Espera a que X responda (vía `xdpyinfo`) y spawnea los daemons
declarados en `autostart.lua`. Log por daemon a `/tmp/lane-<name>.log`.

**Wrapper de sesión** (`bin/lane-session`):
Aplica `xrandr`, ejecuta el autostart, lee `~/.config/lane/wm` (o
`/tmp/lane-wm-choice` si viene de un greeter) y hace `exec` al WM.

En el port C, `c/tools/lane-session-c` lee y elimina
`/tmp/lane-wm-choice`, persiste la elección en `~/.config/lane/wm` y
exporta `LANE_WM`. `laned` aplica ese override al módulo `wm` tanto al
arrancar como al recargar `lane.toml`, sin reescribir la configuración.
`LANE_SESSION_DRY_RUN=1` permite comprobar la elección sin iniciar la
sesión.

**Notificaciones** (`modules/lane-notify`):
Daemon `notifyd.lua` con la spec XDG Notifications sobre dbus
(decoder/encoder propios). Burbujas flotantes con animación y tokens
de tema, cola con `max_visible`, timeout por cliente o de la config.
El fix del decoder (issue #12) y el E2E con bus real están citados en
el README del módulo.

**Bandeja XEmbed** (`modules/lane-tray`):
Host XEmbed (`trayd.lua`) que acepta conexiones externas (p. ej.
`nm-applet`) y está diseñado para incrustarse en la barra.

**Configuración** (`modules/lane-control`):
App que renderiza el schema de `lib.config` (claves por sección,
navegación lateral, edición por tipo con hot-reload, reset al
default con `Delete`). La fila `theme.palette` despliega el catálogo
de paletas (clic o tecla `p`), con swatches inline.

**Multimedia** (`modules/lane-media`):
Base compartida de transporte, playlist y OSD para `lane-music` y
`lane-video`: una sola UI, dos frontales.

**Panel** (`src/panel.lua`, `src/panelapp.lua`):
Ventana con un `TabbedPanel` dentro, con lazy loading de tabs y
crossfade animado. `panelapp.lua` es el esqueleto de procesos que
mantienen paneles on-demand (lo usan screenshot y logout).

---

## 8. Documentación extendida

- **LaneTK**: <https://github.com/Ansmoun/LaneTK>
  Documentación de la API del toolkit. Necesaria para escribir
  widgets o apps nuevas.
- **Lefty**: <https://github.com/Ansmoun/Lefty>
  El greeter (pantalla de login). Es el punto de entrada típico a
  LANE en una sesión completa.
- **Módulos** (`lane-bar`, `lane-files`, `lane-sysmon`, `laneter`, …):
  viven en `modules/` de este mismo repo (monorepo desde 2026-12-13;
  los repos satélite fueron eliminados).
