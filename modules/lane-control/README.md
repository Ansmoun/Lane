# lane-control

App de configuración del entorno Lane, estilo Windows 11: navegación
lateral por secciones y edición de las claves de `lib.config`.

Todo lo que muestra y edita sale del schema de configuración: nada
cableado. Los cambios se escriben con `config.write` + `config.reload`
(hot-reload), así que los consumidores que miran el config (barra,
temas) reaccionan al momento.

## Uso

```sh
./run                        # app interactiva
./run app.lua --duration-ms=8000     # sale sola (para pruebas)
./run app.lua --demo-toggle          # a los 600 ms escribe
                                     # screenshot.delay_ms=5 (E2E sin XTEST)
./run app.lua --demo-picker          # abre el catálogo de paletas (swatches)
```

## Ratón

- Clic en una fila: la selecciona y aplica su acción (toggle/ciclar).
- Clic en la fila `theme.palette`: despliega el catálogo de paletas
  (swatches + nombre); clic en una paleta la aplica y cierra el catálogo.

## Teclas

| Tecla | Acción |
|---|---|
| `Up` / `Down` | Mover la clave seleccionada |
| `Left` / `Right` | Decrementar / incrementar número (paso 0.5 en valores < 2) |
| `Enter` / `Space` | Alternar boolean; ciclar string con opciones conocidas |
| BackSpace | Volver |
| Caracteres | Edición libre en strings sin opciones |
| `q` | Salir |

## Estructura

- `src/control/model.lua` — modelo puro (sin X): `sections`,
  `keys_of_section`, `adjust`, `options_for`, `fmt`,
  `schema_from_config`. Testeable con luajit a secas
  (`./run tests/spec_control.lua`, 10 specs).
- `tab.lua` — Canvas: panel lateral de secciones + filas de claves
  con edición por tipo.
- `app.lua` — arranque, argumentos y demo E2E.

## Schema

`model.schema_from_config` deriva el schema de `config.DEFAULTS`
(público) más un suplemento local con las claves opcionales (default
nil): `theme.palette`, `bar.monitor`, `session.wm`, etc. Cuando
`lib.config` exporte `M.SCHEMA` (petición en Ansmoun/Central- #10),
esta función pasa a leerlo directo con el suplemento como fallback.

## Instalación

Compatible con el instalador del monorepo:

```sh
LANE_MODULE_DIR=$PWD LANE_MODULE_DST=/opt/lane-control tools/install.sh -y
```

El `install.sh` verifica la carga del módulo puro antes de declarar
éxito. Solo requiere LaneTK (no depende de lane-media).
