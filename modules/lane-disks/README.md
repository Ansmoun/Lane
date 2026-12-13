# lane-disks

Aplicación de discos para [LaneTK](https://github.com/Ansmoun/LaneTK).
Muestra particiones montadas, estado SMART y hardware de cada disco.

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónoma: puede
instalarse sin el entorno completo, siempre que LaneTK esté presente.

## Requisitos

- LuaJIT
- LaneTK en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Servidor X en ejecución

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-disks.git
cd lane-disks
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-disks/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
