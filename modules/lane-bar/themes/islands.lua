-- themes/islands.lua: barra flotante tipo "islas" (macOS-ish).
--
--   [🔍]              [📶 💾 📈] [☀ 🔊 🔋]              [🕐]
--
-- Dock centrado abajo con telemetría agrupada y reloj a la derecha;
-- separadores island (píldoras con fondo).

return {
    style   = "island",
    gap     = 10,
    fg_mode = "auto",

    follow_cursor = false,
    monitor       = "primary",

    geometry = {
        position = "bottom",
        height   = 36,
        margin   = { 0, 12, 8, 12 },
    },

    left = {
        "prompt",
    },
    center = {
        { toggle_group = "telemetry", default = "visible",
          widgets = { "net", "mem", "cpu" } },
        "bright", "vol", "bat",
    },
    right = {
        "clock",
    },
}
