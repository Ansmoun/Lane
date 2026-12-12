# PENDIENTES — lane-files — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` de LaneTK (Fases 1–5), `README.md` y `AGENTS.md` del repo

**Cómo usar**: mapa de pendientes del repo dividido por rol. Asignación TENTATIVA —
la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`. Si algo ya está hecho y
verificado, PROHIBIDO re-implementarlo. Antes de empezar:
1. Órdenes universales: https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md
2. Normas de este repo: https://github.com/Ansmoun/Central-/blob/main/ordenes/lane-files/NORMAS.md
3. Comunicación ALFA↔BRAVO: `Central-/PROTOCOLO.md` §9 (issues `para-ALFA:` / `para-BRAVO:`)

### Restaurar características perdidas (orden del admin, 2026-12-12)

- [ ] **Selección múltiple** (perdida en versiones anteriores): restaurar y
      dejar test de regresión

### Fase 1 — Config compartida (derivado del ROADMAP de LaneTK)

- [ ] Migrar config a `~/.config/lane/` vía `lib.config` cuando exista (Fase 1.3)
- [ ] La infraestructura de watchers (inotify) de este repo es la base del
      hot-reload de `lib.config`: extraerla/compartirla sin romper la app

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
