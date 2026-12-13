-- app.lua: lane-control — configuración del entorno (schema de lib.config).
--
--   ./run app.lua [--duration-ms=N] [--demo-toggle] [--demo-cycle]
--                [--demo-step] [--demo-reset] [--demo-string]
--                [--demo-picker]

local App = require("lib.app")

local duration_ms, demo_toggle, demo_cycle, demo_step, demo_reset = nil, false, false, false, false
for _, a in ipairs(arg or {}) do
    local n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    if a == "--demo-toggle" then demo_toggle = true end
    if a == "--demo-cycle" then demo_cycle = true end
    if a == "--demo-step" then demo_step = true end
    if a == "--demo-reset" then demo_reset = true end
    if a == "--demo-string" then demo_string = true end
    if a == "--demo-picker" then demo_picker = true end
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
        -- E2E sin XTEST: abre el catálogo de paletas (picker inline).
        if demo_picker then
            srv:add_timeout(600, function()
                local ok, err = pcall(function()
                    local c = tab.canvas
                    c.sec_idx = 1  -- sección "theme"
                    c.key_idx = 1  -- theme.palette
                    c.picker_open = true
                    c:damage()
                    io.stderr:write("DEMO-PICKER OK\n")
                end)
                if not ok then
                    io.stderr:write("DEMO-PICKER FALLO: " .. tostring(err) .. "\n")
                end
            end)
        end
        -- E2E sin XTEST: cicla un string con opciones conocidas
        -- (screenshot.format png<->jpg) por el camino del modelo.
        if demo_string then
            srv:add_timeout(600, function()
                local ok, err = pcall(function()
                    local config = require("lib.config")
                    local model = require("src.control.model")
                    local cfg = config.get()
                    local cur = (cfg.screenshot and cfg.screenshot.format) or "png"
                    local opts = model.options_for("screenshot.format")
                    local nxt = model.adjust(cur, "string", nil, opts)
                    config.write("screenshot.format", nxt)
                    config.reload()
                    io.stderr:write(("DEMO-STRING OK %s -> %s\n")
                        :format(tostring(cur), tostring(nxt)))
                end)
                if not ok then
                    io.stderr:write("DEMO-STRING FALLO: " .. tostring(err) .. "\n")
                end
            end)
        end
        -- E2E sin XTEST: restaura el default de la clave seleccionada
        -- (tecla Delete en la UI).
        if demo_reset then
            srv:add_timeout(600, function()
                local ok, err = pcall(function()
                    local model = require("src.control.model")
                    local c = tab.canvas
                    -- Apunta a screenshot.delay_ms para que el demo sea
                    -- determinista (la primera sección es theme).
                    local secs = model.sections(c.schema)
                    for si, name in ipairs(secs) do
                        if name == "screenshot" then c.sec_idx = si end
                    end
                    local ks = c:keys()
                    for ki, k in ipairs(ks) do
                        if k.path == "screenshot.delay_ms" then c.key_idx = ki end
                    end
                    c:reset_default()
                    io.stderr:write("DEMO-RESET OK\n")
                end)
                if not ok then
                    io.stderr:write("DEMO-RESET FALLO: " .. tostring(err) .. "\n")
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
