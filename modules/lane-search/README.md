# lane-search

Buscador de archivos para [LaneTK](https://github.com/Ansmoun/LaneTK).
Búsqueda por nombre sobre directorios raíz configurables, con
resultados en tabla (ruta, tamaño) y navegación por teclado.

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónoma: puede
instalarse sin el entorno completo, siempre que LaneTK esté presente.

## Requisitos

- LuaJIT
- LaneTK en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Servidor X en ejecución
- `fd` para la búsqueda de archivos

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-search.git
cd lane-search
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-search/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
