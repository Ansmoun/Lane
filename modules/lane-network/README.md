# lane-network

Monitor de red para [LaneTK](https://github.com/Ansmoun/LaneTK).
Panel con tres sub-tabs:

- **Conexión**: interfaz activa, anillo de RX, spark RX/TX, info y ping.
- **Registro**: totales de tráfico hoy/semana/mes y por interfaz.
- **Redes**: redes inalámbricas disponibles.

Forma parte del ecosistema del entorno
[Lane](https://github.com/Ansmoun/Lane) pero es autónomo: puede
instalarse sin el entorno completo, siempre que LaneTK esté presente.

## Requisitos

- LuaJIT
- LaneTK en `/opt/lanetk` o clonado en `~/proyectos/lanetk`
- Servidor X
- `nmcli` o `iwgetid` (opcional, para redes inalámbricas)

## Instalación

```sh
git clone https://github.com/Ansmoun/lane-network.git
cd lane-network
sudo tools/install.sh
```

## Uso

```sh
/opt/lane-network/run app.lua
```

O desde el working tree:

```sh
./run app.lua
```

La ventana se cierra con `Escape`.

## Licencia

GPL-3.0. Ver [LICENSE](LICENSE).
