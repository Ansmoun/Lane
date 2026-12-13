-- themes/compact.lua: barra compacta para portátiles (Celeron 847).
--
--   [🔋 🕐]
--
-- Solo batería y reloj a la derecha, height mínimo: menos widgets =
-- menos timers y menos daño (presupuesto de rendimiento del DOO).

return {
    style   = "gap",
    gap     = 12,
    fg_mode = "auto",

    follow_cursor = false,
    monitor       = "primary",

    geometry = {
        position = "bottom",
        height   = 22,
        margin   = { 0, 0, 0, 0 },
    },

    left = {},
    center = {},
    right = {
        "bat", "clock",
    },
}
