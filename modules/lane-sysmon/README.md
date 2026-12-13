# lane-sysmon

Monitor de recursos para [LaneTK](https://github.com/Ansmoun/LaneTK).
Panel con tabs: General, CPU, RAM y GPU, con gráficos históricos y
valores de sensor en vivo.

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónomo: puede
instalarse sin el entorno completo, siempre que LaneTK esté presente.

## Requisitos

- LuaJIT
- LaneTK en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Servidor X

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-sysmon.git
cd lane-sysmon
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-sysmon/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
