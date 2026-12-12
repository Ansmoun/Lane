# PENDIENTES — laneter — lista ALFA

> Actualizada: 2026-12-12 · Origen: cuartel (`Ansmoun/Central-`) · La mantiene el COORD
> Fuentes: `ROADMAP.md` de LaneTK (Fases 1–5), `README.md` y `AGENTS.md` del repo

**Cómo usar**: mapa de pendientes del repo dividido por rol. Asignación TENTATIVA —
la fija el COORD en cada `ORDEN-ALFA-<fecha>.md`. Si algo ya está hecho y
verificado, PROHIBIDO re-implementarlo. Antes de empezar:
1. Órdenes universales: https://github.com/Ansmoun/Central-/blob/main/ordenes/universales/ORDEN-UNIVERSAL.md
2. Normas de este repo: https://github.com/Ansmoun/Central-/blob/main/ordenes/laneter/NORMAS.md

### Mantenimiento

- [ ] Seguir Server/Window de LaneTK (poll loop) tras cada cambio del toolkit
- [ ] Verificar el binding FFI de libvterm (`bindings/cdef/`) contra libvterm
      0.3.x en las distros objetivo (Void: `libvterm`; Debian: `libvterm0`)
- [ ] Mantener `tools/install.sh` (instalación en /opt y .desktop) operativo

## Regla de reloj

Sesión de 7h30; a las 5h de reloj, modo cierre (unidad, commit, ESTADO, REPORTE).
Push mínimo cada 20 min. El detalle vive en `Central-/PROTOCOLO.md`.
