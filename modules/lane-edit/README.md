# lane-edit — editor de texto de Lane

Editor básico sobre el widget `TextArea` de LaneTK (multi-línea,
UTF-8): abrir/guardar, búsqueda con avance y wrap, indicador de
modificación. Sin un solo `os.execute`.

## Uso

```sh
./run app.lua [archivo] [--duration-ms=N]
```

- `Ctrl+S` guarda; `Ctrl+F` abre búsqueda (Enter busca siguiente,
  Esc vuelve al texto); `Esc` sale de búsqueda.
- Edición: escritura directa, BackSpace/Delete unen líneas,
  flechas/Home/End; el cursor recuerda la columna al moverse
  verticalmente.

## Componentes

- `tab.lua` — TextArea + fila de búsqueda + barra de estado
  (`ruta ● — N líneas`).
- Widget `TextArea`: vive en LaneTK (`src/lib/widgets/textarea.lua`),
  con sus propios specs (`tests/spec_textarea.lua`, 12 specs).

## Pruebas e instalación

```sh
LANETK_DIR=<árbol lanetk> ./run tests/spec_edit.lua    # 7 specs (apertura, guardado, atajos)
LANE_MODULE_DIR=modules/lane-edit tools/install.sh -y
```
