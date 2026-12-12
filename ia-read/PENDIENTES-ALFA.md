# PENDIENTES — lane-bar — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` de LaneTK (Fases 1–5), `README.md` y `AGENTS.md` del repo

**Cómo usar**: mapa de pendientes del repo dividido por rol. Asignación TENTATIVA —
la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`. Si algo ya está hecho y
verificado, PROHIBIDO re-implementarlo. Antes de empezar:
1. Órdenes universales: https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md
2. Normas de este repo: https://github.com/Ansmoun/Central-/blob/main/ordenes/lane-bar/NORMAS.md

### Fase 1 — Rediseño (el trabajo grande, derivado del ROADMAP de LaneTK)

- [ ] Barra modular declarativa: módulos (taskbar, workspaces, tray, reloj,
      volumen...) que LEEN config, sin valores cableados a mano
- [ ] Participar en la definición del schema real: `bar` (posición, grosor,
      gap, módulos y su orden, skins), `keys`, `apps` — modela la barra NUEVA
- [ ] Migrar a `~/.config/lane/` vía `lib.config` cuando exista (Fase 1.3)
- [ ] Quitar acoplamiento al WM propio: solo EWMH (Fase 4.3)

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
