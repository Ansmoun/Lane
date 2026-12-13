-- app.lua: reproductor de video de Lane (frontal video de lane-media).
--
--   ./run app.lua <directorio> [--duration-ms=N] [--backend=NOMBRE]
--
-- Backend por --backend o LANE_VIDEO_BACKEND (default "null"; el de
-- libmpv se registra cuando el COORD acuerde el de B3, issue coord- #9).

local App = require("lib.app")

local dir, duration_ms, backend = nil, nil, nil
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    n = a:match("^--backend=([%w%-]+)$"); if n then backend = n end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or "."

local app = App.new {
    name  = "video",
    title = "LANE \xe2\x80\x94 Video",
    width = 720, height = 520,
    build = function(srv, T)
        local tab = require("tab").new(srv, T, { dir = dir, backend = backend })
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
