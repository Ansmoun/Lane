-- themes/underline.lua: barra mínima con subrayado por widget.
--
--   [start]      [title]      [vol  bright  bat  clock]
--
-- Para equipos de pocos recursos: sin telemetría por defecto y
-- contenido mínimo; el subrayado marca el widget activo.

return {
    style   = "underline",
    gap     = 14,
    fg_mode = "flat",

    follow_cursor = false,
    monitor       = "primary",

    geometry = {
        position = "top",
        height   = 24,
        margin   = { 0, 0, 0, 0 },
    },

    left = {
        "start",
    },
    center = {
        "tasklist",
    },
    right = {
        "vol", "bat", "clock",
    },
}
