# lane-battery

Aplicación de batería para [LaneTK](https://github.com/Ansmoun/LaneTK).
Muestra el estado, la capacidad, la salud y la historia de carga de la
batería del sistema.

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónoma: puede
instalarse y usarse sin el entorno completo, siempre que LaneTK esté
presente.

## Requisitos

- LuaJIT
- LaneTK instalado en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Un servidor X en ejecución
- Acceso a `/sys/class/power_supply/BAT*`

En escritorio sin batería, la app muestra un aviso ("Sin batería
detectada") en lugar de telemetría.

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-battery.git
cd lane-battery
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-battery/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se centra en el monitor del cursor. Se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
