# lane-video

Reproductor de video de Lane (B3), frontal de video sobre la base
compartida `lane-media` (player + transport_ui + playlist + backends).

## Estado

Shell completa con backend `null`: escaneo de biblioteca, transporte,
OSD y navegación. El backend real (libmpv vía FFI) se registrará cuando
el COORD apruebe la propuesta (issue coord- #9 en Central-); el módulo
no cambia: el backend se registra por nombre y se elige con
`--backend=NOMBRE` o `LANE_VIDEO_BACKEND`.

## Uso

    ./run app.lua <directorio> [--duration-ms=N] [--backend=NOMBRE]

Teclas: Enter reproduce, Space play/pausa, n/p siguiente/anterior,
Left/Right buscan ±10 s.

## Instalación

    LANE_MODULE_DIR=<modules/lane-video> tools/install.sh -y

Requiere `lane-media` instalado antes. Compatible con `LANE_MODULE_DST`
y `--no-modules` del instalador del monorepo.

## Pruebas

    ./run tests/spec_video.lua      # 9 specs puros (frame, OSD, biblioteca, playlist)
