-- themes/arrow.lua: barra clásica de WM con separadores flecha.
--
--   [🔍]                [📶>💾>📈>🌡] [☀>🔊>🔋>🕐]
--
-- Telemetría completa visible, estilo terminal retro: todo lo que
-- muestra, coloreado por widget (fg_mode auto).

return {
    style   = "arrow",
    gap     = 8,
    fg_mode = "auto",

    follow_cursor = false,
    monitor       = "primary",

    geometry = {
        position = "top",
        height   = 26,
        margin   = { 0, 0, 0, 0 },
    },

    left = {
        "start",
        "prompt",
    },
    center = {},
    right = {
        { toggle_group = "telemetry", default = "visible",
          widgets = { "net", "mem", "gpu", "cpu", "temp" } },
        "bright", "vol", "bat", "clock",
    },
}
