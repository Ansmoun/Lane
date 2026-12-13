-- app.lua: reproductor de música de Lane (frontal audio de lane-media).
--
--   ./run app.lua <directorio> [--duration-ms=N]
--
-- Backend por LANE_MUSIC_BACKEND (default "null"; el backend de audio
-- real se registra cuando el COORD acuerde el de B3, issue coord- #9).

local App = require("lib.app")

local dir = nil
local duration_ms = nil
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or "."

local app = App.new {
    name  = "music",
    title = "LANE \xe2\x80\x94 M\xc3\xbasica",
    width = 640, height = 420,
    build = function(srv, T)
        local tab = require("tab").new(srv, T, { dir = dir })
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
