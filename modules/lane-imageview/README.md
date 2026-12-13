# lane-imageview — visor de imágenes de Lane

Visor de imágenes para el entorno Lane, construido sobre LaneTK y el
módulo unificado de imágenes `lib.images` (B1: LRU con presupuesto de
bytes, decode vía cairo nativo para PNG).

## Uso

```sh
./run app.lua <directorio> [--start=N] [--auto-next-ms=N] [--duration-ms=N]
```

- `<directorio>`: carpeta con imágenes (png, jpg, jpeg, webp, gif, bmp,
  svg, xpm, tiff, tif, avif). Orden alfabético.
- `--start=N`: índice inicial (1-based).
- `--auto-next-ms=N`: modo presentación, avanza cada N ms.
- `--duration-ms=N`: sale solo tras N ms (para pruebas E2E headless).
- `LANE_IMAGEVIEW_BUDGET_KB`: presupuesto del LRU en KiB (default 48 MiB).

## Controles

- `Right` / `Left`: siguiente / anterior imagen (con wrap).
- `+` / `-`: zoom (límites 0.1–8). `0`: fit. `r`: rotar 90°.
- `f` / `F11` o `--fullscreen`: pantalla completa (mismo mecanismo que
  lane-video).
- Arrastrar con el ratón: pan. Rueda: zoom.
- Tira inferior: miniaturas (cache en `$XDG_CACHE_HOME/lane-imageview/`,
  `<md5>.png`); clic para saltar a la imagen.

## Arquitectura

- `src/viewer/state.lua` — estado puro del visor (índice, zoom, pan,
  rotación) + funciones puras `fit_zoom()` y `draw_rect()`; specs en
  `tests/spec_viewer.lua`.
- `src/viewer/canvas.lua` — widget `Area` que dibuja la imagen con
  zoom/pan/rotación vía cairo, carga con cache LRU a display×2 y
  precarga la vecina en un timer.
- `tab.lua` — pestaña del visor: listado FFI (opendir/readdir), filtro
  por extensión, miniaturas, tira `Gallery` de LaneTK y teclado.

## Instalación

Compatible con `LANE_MODULE_DIR` / `LANE_MODULE_DST` y `--no-modules`
del instalador del monorepo:

```sh
LANE_MODULE_DIR=modules/lane-imageview tools/install.sh -y
```

o directo:

```sh
sudo modules/lane-imageview/tools/install.sh -y   # instala en /opt/lane-imageview
```

## Pruebas

```sh
LANETK_DIR=<árbol lanetk> ./run tests/spec_viewer.lua   # 8 specs
```

E2E visual (Xvfb :97, patrón de LaneTK NORMAS): capturas verificadas
por píxeles — imagen índice 1 (fondo 40,120,220 + rectángulo
255,220,0 al centro) e índice 2 (220,60,60).
