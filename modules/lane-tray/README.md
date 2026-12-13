# lane-tray

Systray XEmbed de Lane: implementa el spec freedesktop system tray
(selección `_NET_SYSTEM_TRAY_S<screen>` + protocolo XEmbed) y embebe
los iconos de aplicaciones (nm-applet, volumeicon, ...) en una tira
override-redirect en la esquina superior derecha.

Los iconos son ventanas hijas REALES (reparent): el click les llega
nativamente del servidor X, sin pasar por este proceso. El host solo
gestiona adquisición de la selección, layout y ciclo de vida.

## Uso

```sh
./run trayd.lua                    # tira por defecto (22px, margen 4)
./run trayd.lua --icon-size=24 --margin=6 --y=0
```

Opciones: `--icon-size`, `--margin`, `--pad`, `--gap`, `--y`,
`--timeout-s` (seguridad para pruebas: alarma SIGALRM).

Para integrarse en otro proceso (p. ej. lane-bar) no hace falta el
daemon: `src/tray/host.lua` acepta una conexión xcb externa.

```lua
local host_mod = require("src.tray.host")
local host = host_mod.new(conn, { icon_size = 22, on_change = ... })
-- en el bucle de eventos propio: host:handle(ev)
```

## Arquitectura

- `src/tray/host.lua` — host XEmbed: adquiere la selección, anuncia el
  manager con un ClientMessage `MANAGER` al root, atiende los dock
  requests (`_NET_SYSTEM_TRAY_OPCODE` / `SYSTEM_TRAY_REQUEST_DOCK`),
  embebe con `change_save_set` + `reparent_window` + `XEMBED_EMBEDDED_NOTIFY`,
  mantiene el layout (slot por índice, tamaño fijo del icono) y expulsa
  los iconos muertos (`DestroyNotify`).
- `src/tray/layout.lua` — geometría pura (testeable sin X).
- `src/tray/xcb_extra.lua` — funciones xcb que LaneTK aún no expone
  (`xcb_reparent_window`, `xcb_change_save_set`, `xcb_set_selection_owner`,
  `xcb_get_selection_owner` + reply) y un `wait_event` propio (poll sobre
  el fd: `xcb_wait_for_event` no está declarado en el cdef de LaneTK,
  ver issue `para-ALFA` en el cuartel).
- `src/tray/client_demo.lua` — cliente XEmbed de prueba (publica
  `_XEMBED_INFO`, pide dock, imprime `TRAY-EMBEDDED`/`TRAY-CLICK`).
- `trayd.lua` — daemon: conexión propia, tira, bucle de eventos.

## Pruebas

```sh
./run tests/spec_layout.lua        # geometría pura (7 specs)
# E2E en Xvfb :97 (una sola llamada bash):
Xvfb :97 -screen 0 1280x800x24 &
./run trayd.lua --timeout-s=30 &
./run src/tray/client_demo.lua --self-click-ms=1200
# esperado: TRAY-EMBEDDED / TRAY-CLICK, y en el log del daemon
# "iconos visibles: 1"; el icono queda dentro de la tira (screenshot).
```

Nota sobre el click: las pruebas automatizadas no usan XTEST; el
ButtonPress se inyecta como evento sintético a la ventana embebida,
la misma ventana y evento que recibiría un click real.

## Instalación

`tools/install.sh` instala en `/opt/lane-tray/` (patrón común de los
módulos; compatible con `LANE_MODULE_DIR` desde el instalador del
monorepo y con `LANE_MODULE_DST` para pruebas sin root).

Requiere LaneTK en `/opt/lanetk`. El daemon debe arrancar después del
WM/entorno base (necesita el root de la pantalla).
