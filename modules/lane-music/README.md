# lane-music — reproductor de música de Lane

Frontal de audio sobre la base compartida **lane-media** (B4): usa la
misma clase de transporte (`src.media.player`) y la misma fila de
controles (`src.media.transport_ui`) que el reproductor de video.
Diseño data-driven; el backend se elige con `LANE_MUSIC_BACKEND`
(default `null`). El backend de audio real se registrará cuando el
COORD acuerde el de B3 (issue `coord-` #9 de Central-).

## Uso

```sh
./run app.lua <directorio-con-audio> [--duration-ms=N]
```

- Tabla de pistas (LaneTK `Table`): doble click o Enter reproduce;
  click simple carga (estado paused/ready).
- Teclado: `Enter` reproducir selección, `Space` play/pausa,
  `n`/`p` siguiente/anterior (wrap).

## Componentes

- `src/music/library.lua` — escaneo FFI del directorio (opendir con
  layout glibc real), filtro por extensión y orden alfabético.
- `tab.lua` — tabla + transporte; `app.lua` — entrada.

## Pruebas e instalación

```sh
LANETK_DIR=<árbol lanetk> LANE_MEDIA_DIR=../lane-media ./run tests/spec_library.lua
LANETK_DIR=<árbol lanetk> LANE_MEDIA_DIR=../lane-media ./run tests/spec_keys.lua
```

`spec_keys.lua` verifica el contrato de teclado de `tab.lua`
(Return/space/n/p/Left/Right → load+play/toggle/next/prev/seek)
con stubs de widgets y player: puro, sin X ni audio.
```

Instalación (requiere lane-media instalado en /opt/lane-media):

```sh
LANE_MODULE_DIR=modules/lane-music tools/install.sh -y
```
