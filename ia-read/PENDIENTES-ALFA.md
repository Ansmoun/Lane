# PENDIENTES — Lane — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` de LaneTK (Fases 1–5), `README.md` y `AGENTS.md` del repo

**Cómo usar**: mapa de pendientes del repo dividido por rol. Asignación TENTATIVA —
la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`. Si algo ya está hecho y
verificado, PROHIBIDO re-implementarlo. Antes de empezar:
1. Órdenes universales: https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md
2. Normas de este repo: https://github.com/Ansmoun/Central-/blob/main/ordenes/Lane/NORMAS.md

### Sesión y entorno (derivado del ROADMAP de LaneTK, Fase 4)

- [ ] Convertir la documentación de sesión en **lane-session ejecutable**:
      script que levanta la sesión con el WM que se le pase (i3, openbox,
      labwc o el propio)
- [ ] Auditar y quitar acoplamiento al WM propio: solo EWMH
      (`_NET_NUMBER_OF_DESKTOPS`, `_NET_CLIENT_LIST`, struts)
- [ ] Mantener componentes base: wallpaper, dispatcher de eventos
      (`apps/events.lua`), screenshot, logout, autostart

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
