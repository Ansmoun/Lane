# lane-procs

Gestor de procesos para [LaneTK](https://github.com/Ansmoun/LaneTK).
Lista de procesos ordenable por columna, con filtro por nombre y menú
contextual para enviar señales (`TERM`, `KILL`, `STOP`, `CONT`).

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónoma: puede
instalarse sin el entorno completo, siempre que LaneTK esté presente.

## Requisitos

- LuaJIT
- LaneTK en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Servidor X en ejecución

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-procs.git
cd lane-procs
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-procs/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
