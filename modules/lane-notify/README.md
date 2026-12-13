# lane-notify

Daemon de notificaciones XDG para Lane: sirve
`org.freedesktop.Notifications` en el bus de sesión y muestra las
notificaciones como burbujas de LaneTK (esquina superior derecha).

Implementación 100% Lua/LuaJIT: el cliente D-Bus es FFI directo sobre
sockets unix (`src/notify/dbus.lua`), sin dependencias de GDBus ni de
`dbus-send` en tiempo de ejecución.

## Uso

```sh
./run notifyd.lua            # modo escritorio: burbujas LaneTK
./run notifyd.lua --headless --duration-ms=8000
                             # sin X: atiende el bus y registra
                             # NOTIFY/CLOSED/ACTION en stdout (CI)
```

Prueba manual con cualquier cliente del spec:

```sh
notify-send -t 3000 -a Prueba "Hola" "Cuerpo de la notificación"
notify-send -t 0 "Persistente" "se cierra con CloseNotification"
```

## Acciones

Las notificaciones con acciones (`notify-send -A` o el par `actions`
del spec) muestran hasta **3 botones** al pie de la burbuja. Clic en
un botón emite `ActionInvoked (us)` con su clave y cierra la burbuja
(reason 2, dismissed). Si la notificación trae la acción `default`,
el clic en el cuerpo la invoca (spec XDG); sin `default`, el clic en
el cuerpo es dismiss.

```sh
notify-send "Descarga" "¿Abrir la carpeta?" -A "open=Abrir" -A "dismiss=Ignorar"
```

## Configuración

El daemon lee `session.notifications` de la config compartida
(`lib.config`) con fallbacks si las claves aún no existen:

| Clave | Default | Significado |
|---|---|---|
| `session.notifications.default_timeout` | 5000 | ms si el cliente manda `-1` |
| `session.notifications.width` | 340 | ancho de burbuja (px) |
| `session.notifications.margin` | 12 | margen al borde (px) |
| `session.notifications.gap` | 8 | separación entre burbujas (px) |
| `session.notifications.max_visible` | 4 | burbujas simultáneas (expulsa la más antigua) |

```sh
~/.config/lane/desktop.lua:
return {
  session = {
    notifications = { max_visible = 2, default_timeout = 3000 },
  },
}
```

## Arquitectura

- `src/notify/dbus.lua` — cliente D-Bus puro-Lua: SASL EXTERNAL,
  marshalling completo (`s u i n q y b x t d o g a v`, structs y dicts),
  `call()` bloqueante, `dispatch()` no bloqueante, señales y replies.
- `src/notify/service.lua` — estado UI-agnóstico del spec XDG: los 4
  métodos (`Notify`, `CloseNotification`, `GetCapabilities`,
  `GetServerInformation`), señales `NotificationClosed` y
  `ActionInvoked`, expiración por reloj monotónico y presión
  `max_visible` (por defecto 5; expulsa la más vieja con motivo 1).
- `src/notify/bubble.lua` — burbujas LaneTK sobre el patrón popover:
  apiladas arriba-derecha, wrap del cuerpo por Pango, `body-markup`,
  barra lateral del color de acento del tema, cierre por click o Esc.
- `notifyd.lua` — entrada: conecta al bus, attachea el servicio y corre
  el Server de LaneTK (modo escritorio) o el loop headless (pruebas).

Motivos de cierre (spec): 1 expirada, 2 cerrada por el usuario,
3 `CloseNotification`, 4 indefinido.

## Pruebas

```sh
./run tests/spec_dbus.lua        # marshalling (7 specs, sin bus)
./run tests/spec_service.lua     # servicio (11 specs, sin bus)
./run tests/spec_dbus_live.lua   # contra un bus de sesión real
```

## Instalación

`tools/install.sh` instala en `/opt/lane-notify/` (mismo patrón que los
demás módulos; compatible con `LANE_MODULE_DIR` desde el instalador del
monorepo). El daemon necesita un bus de sesión: arrancarlo desde
`autostart` o después de `dbus-daemon --session`.

Requiere LaneTK instalado en `/opt/lanetk` (modo escritorio); en modo
headless no lo necesita.
