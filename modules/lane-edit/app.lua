-- app.lua: editor de texto de Lane.
--
--   ./run app.lua [archivo] [--duration-ms=N]
--
-- Ctrl+S guarda, Ctrl+F busca, Esc cierra (o sale de búsqueda).

local App = require("lib.app")

local path = nil
local duration_ms = nil
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
path = args[1]

local app = App.new {
    name  = "edit",
    title = "LANE \xe2\x80\x94 Editor",
    width = 720, height = 480,
    build = function(srv, T)
        local tab = require("tab").new(srv, T, { path = path })
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
