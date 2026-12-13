-- app.lua: lane-control — configuración del entorno (schema de lib.config).
--
--   ./run app.lua [--duration-ms=N] [--demo-toggle] [--demo-cycle]
--                [--demo-step]

local App = require("lib.app")

local duration_ms, demo_toggle, demo_cycle, demo_step = nil, false, false, false
for _, a in ipairs(arg or {}) do
    local n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    if a == "--demo-toggle" then demo_toggle = true end
    if a == "--demo-cycle" then demo_cycle = true end
    if a == "--demo-step" then demo_step = true end
end

local app = App.new {
    name  = "control",
    title = "LANE \xe2\x80\x94 Control",
    width = 720, height = 480,
    build = function(srv, T)
        local tab = require("tab").new(srv, T, {})
        -- E2E sin XTEST: un toggle programático del primer booleano.
        if demo_toggle then
            srv:add_timeout(600, function()
                local ok = pcall(function()
                    local config = require("lib.config")
                    config.write("screenshot.delay_ms", 5)
                    config.reload()
                end)
                if not ok then io.stderr:write("DEMO-TOGGLE FALLO\n") end
            end)
        end
        -- E2E sin XTEST: cicla theme.palette por el camino del modelo
        -- (string con opciones conocidas) y recarga.
        -- E2E sin XTEST: ajusta un número (+1) por el camino del
        -- modelo (paso 0.5 para valores < 2).
        if demo_step then
            srv:add_timeout(600, function()
                local ok, err = pcall(function()
                    local config = require("lib.config")
                    local model = require("src.control.model")
                    local cfg = config.get()
                    local cur = (cfg.screenshot and cfg.screenshot.delay_ms) or 5
                    local nxt = model.adjust(cur, "number", 1)
                    config.write("screenshot.delay_ms", nxt)
                    config.reload()
                    io.stderr:write(("DEMO-STEP OK %s -> %s\n")
                        :format(tostring(cur), tostring(nxt)))
                end)
                if not ok then
                    io.stderr:write("DEMO-STEP FALLO: " .. tostring(err) .. "\n")
                end
            end)
        end
        if demo_cycle then
            srv:add_timeout(600, function()
                local ok, err = pcall(function()
                    local config = require("lib.config")
                    local model = require("src.control.model")
                    local cfg = config.get()
                    local cur = cfg.theme and cfg.theme.palette or nil
                    local nxt = model.adjust(cur or "gruvbox-warm",
                        "string", nil, { "gruvbox-warm", "nord" })
                    config.write("theme.palette", nxt)
                    config.reload()
                    io.stderr:write(("DEMO-CYCLE OK %s -> %s\n")
                        :format(tostring(cur), tostring(nxt)))
                end)
                if not ok then
                    io.stderr:write("DEMO-CYCLE FALLO: " .. tostring(err) .. "\n")
                end
            end)
        end
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
