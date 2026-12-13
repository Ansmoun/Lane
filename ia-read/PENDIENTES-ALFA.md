# PENDIENTES — Lane — lista ALFA

> Actualizada: 2026-12-13 (rev. 3, jornada 5h) · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Estado: SIN sesión de código aún; los avances de toolkit de LaneTK
> (foco EWMH, soak) viven en ramas `vibe/` de LaneTK pendientes de merge
> Fuentes: `ROADMAP.md` de LaneTK (Fases 1–5), `README.md` y `AGENTS.md` del repo

**Cómo usar**: mapa de pendientes del repo dividido por rol. Asignación TENTATIVA —
la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`. Si algo ya está hecho y
verificado, PROHIBIDO re-implementarlo. Antes de empezar:
1. Órdenes universales: https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md
2. Normas de este repo: https://github.com/Ansmoun/Central-/blob/main/ordenes/Lane/NORMAS.md
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` / `para-BRAVO:`)

### Objetivo del admin (2026-12-12): evolucionar Lane de front-end a DE agnóstico REAL

- [ ] Que Lane funcione igual con cualquier WM (no solo el propio): la sesión,
      la barra y las apps no deben asumir NADA del WM (solo EWMH)
- [ ] Cambio de gestor de ventanas soportado y documentado (i3, openbox,
      labwc, el propio) vía lane-session

### Sesión y entorno (derivado del ROADMAP de LaneTK, Fase 4)

- [ ] Convertir la documentación de sesión en **lane-session ejecutable**:
      script que levanta la sesión con el WM que se le pase (i3, openbox,
      labwc o el propio)
- [ ] Auditar y quitar acoplamiento al WM propio: solo EWMH
      (`_NET_NUMBER_OF_DESKTOPS`, `_NET_CLIENT_LIST`, struts)
- [ ] Mantener componentes base: wallpaper, dispatcher de eventos
      (`apps/events.lua`), screenshot, logout, autostart

## Regla de reloj

Sesión de 5h; a las 4h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
