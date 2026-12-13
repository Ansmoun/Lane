-- app.lua: visor de imágenes de Lane (B2).
--
--   ./run app.lua <directorio> [--start N] [--auto-next-ms N] [--duration-ms N]
--
-- Navegación: Left/Right (carrusel), +/- zoom, 0 ajustar, r rotar,
-- arrastre para pan, rueda para zoom, Esc cierra.

local App    = require("lib.app")
local images = require("lib.images")

local dir = "."
local start, auto_next_ms, duration_ms = nil, nil, nil
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--start=(%d+)$");        if n then start = tonumber(n) end
    n = a:match("^--auto%-next%-ms=(%d+)$"); if n then auto_next_ms = tonumber(n) end
    n = a:match("^--duration%-ms=(%d+)$");  if n then duration_ms = tonumber(n) end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or "."

-- Presupuesto de la cache LRU por variable de entorno (o 48 MiB).
local budget = tonumber(os.getenv("LANE_IMAGEVIEW_BUDGET_KB"))
if budget then images.configure({ budget_bytes = budget * 1024 }) end

local tab

local app = App.new {
    name  = "imageview",
    title = "LANE \xe2\x80\x94 Visor de im\xc3\xa1genes",
    width = 960, height = 640,
    build = function(srv, T)
        tab = require("tab").new(srv, T, {
            dir = dir, start = start,
        })
        if auto_next_ms then
            tab.canvas.srv = srv
            srv:add_timer(auto_next_ms, function()
                tab.state:next()
            end)
        end
        if duration_ms then
            srv:add_timeout(duration_ms, function() app.srv:stop() end)
        end
        return tab
    end,
}

app:run()
