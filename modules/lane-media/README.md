# lane-media — base de medios compartida de Lane (B4)

Modelo y UI de transporte **compartidos** por el reproductor de video
(`lane-video`, B3) y el de música (LaneTK BRAVO): una sola clase de
transporte y una sola fila de controles, dos frontales.

## Componentes

- `src/media/format.lua` — puro: `fmt_time`, `osd_time`, filtros
  `is_audio`/`is_video` (extensiones).
- `src/media/playlist.lua` — puro: playlist con wrap, add/remove/clear,
  `add_dir` con filtro y orden alfabético, `on_change`.
- `src/media/backend.lua` — **interfaz de backends** + registro:
  `M.register(name, factory)`, `M.new(name, opts)`, `M.available()`.
  Incluye backend `null` (avance simulado con reloj inyectable, para
  specs y demo). El backend real de video (libmpv) se registrará desde
  su módulo: lane-media no conoce libmpv.
- `src/media/player.lua` — el transporte: playlist + estado
  (playing/paused/stopped) + callbacks `on_state`/`on_track`/`on_tick`,
  `next/prev/seek/set_pos/volume`, polling de posición opcional con el
  server de LaneTK.
- `src/media/transport_ui.lua` — LA fila de controles (⏮ ▶/⏸ ⏭ +
  título + tiempo), construida con widgets LaneTK y **tokens del
  tema** (`accent_rgb`, `fg_rgb`, `bg_card_rgb` con fallback neutro):
  cambiar de paleta no requiere tocar código. Encadena los callbacks
  del player sin pisar los del frontal.

## Uso desde un frontal

```lua
local Player = require("src.media.player")
local player = Player.new { backend = "null" }  -- o "libmpv"
local tui = require("src.media.transport_ui").new { player = player, theme = T }
layout:add(tui.widget)
player:start_polling(250)
```

## Pruebas y demo

```sh
LANETK_DIR=<árbol lanetk> ./run tests/spec_media.lua    # 16 specs
./run app.lua <directorio-con-audio> --duration-ms=9000 # demo Xvfb
LANE_MEDIA_BACKEND=<nombre> ./run app.lua ...           # otro backend
```

## Instalación

Compatible con `LANE_MODULE_DIR` / `LANE_MODULE_DST` y `--no-modules`:

```sh
LANE_MODULE_DIR=modules/lane-media tools/install.sh -y
```
