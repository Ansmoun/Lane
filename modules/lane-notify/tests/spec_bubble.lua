-- spec_bubble.lua: specs del Manager de burbujas (lógica pura con stubs).
-- Uso: ./run tests/spec_bubble.lua

local function stub(name, tbl) package.preload[name] = function() return tbl end end

local wins = {}
stub("lib.window", { new = function(srv, opts)
    local w = { opts = opts, x = opts.x, y = opts.y,
                width = opts.width, height = opts.height,
                shown = false }
    function w:show() self.shown = true end
    function w:hide() self.shown = false end
    function w:close() self.shown = false end
    function w:damage_all() end
    function w:draw() end
    wins[#wins + 1] = w
    return w
end })
stub("lib.xcb", { flush = function() end })
stub("lib.cairo", setmetatable({}, { __index = function() return function() end end }))
stub("lib.pango", { measure = function(t, font)
    return #(t or "") * 7, 14 end,
    draw_text = function() end })
stub("lib.screens", { list = function()
    return { { w = 1280, h = 800 } } end })
stub("lib.log", { info = function() end, warn = function() end })

local bubble = require("src.notify.bubble")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": "
        .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)")
        :format(tostring(b), tostring(a), ctx or "")) end
end

local function item(id, summary)
    return { id = id, app_name = "t", summary = summary or "s",
             body = "", actions = {}, timeout = 0 }
end

spec("geometría por defecto (340 de ancho, margen 12)", function()
    local m = bubble.Manager.new({})
    m:show(item(1))
    local w = wins[#wins]
    eq(w.width, 340, "ancho")
    eq(w.x, 1280 - 340 - 12, "x = ancho_pantalla - ancho - margen")
    eq(w.y, 12, "y = margen")
end)

spec("geometría por opts (width/gap/margin)", function()
    local m = bubble.Manager.new({}, { width = 200, margin = 30 })
    m:show(item(1))
    local w = wins[#wins]
    eq(w.width, 200, "ancho override")
    eq(w.x, 1280 - 200 - 30, "x con margen override")
end)

spec("max_visible expulsa la más antigua (la de arriba)", function()
    local m = bubble.Manager.new({}, { max_visible = 2 })
    m:show(item(1)); m:show(item(2))
    eq(m:count(), 2, "dos visibles")
    m:show(item(3))
    eq(m:count(), 2, "sigue en dos")
    eq(m.bubbles[1], nil, "la id 1 (arriba) fue expulsada")
    eq(m.bubbles[3] ~= nil, true, "la nueva está")
end)

spec("sin max_visible no expulsa", function()
    local m = bubble.Manager.new({})
    m:show(item(1)); m:show(item(2)); m:show(item(3))
    eq(m:count(), 3, "tres visibles")
end)

spec("re-show de la misma id reemplaza (hide+show)", function()
    local m = bubble.Manager.new({})
    m:show(item(1))
    m:show(item(1))
    eq(m:count(), 1, "una sola burbuja")
end)

spec("icono por ruta: images.surface recibe el path", function()
    local got = nil
    package.loaded["lib.images"] = nil
    package.preload["lib.images"] = function()
        return { surface = function(p, w, h)
            got = { p, w, h }; return "SURF" end }
    end
    local m = bubble.Manager.new({})
    m:show({ id = 20, app_name = "t", summary = "s", body = "",
             app_icon = "/tmp/icono.png", actions = {}, timeout = 0 })
    eq(got[1], "/tmp/icono.png")
    eq(got[2], 24); eq(got[3], 24)
    package.preload["lib.images"] = nil
end)

spec("icono por nombre: resuelve vía lib.icon_theme", function()
    local resolved, surf_path = nil, nil
    package.loaded["lib.icon_theme"] = nil
    package.loaded["lib.images"] = nil
    package.preload["lib.icon_theme"] = function()
        return { resolve = function(n, s)
            resolved = { n, s }; return "/usr/share/icons/x.png" end }
    end
    package.preload["lib.images"] = function()
        return { surface = function(p) surf_path = p; return "SURF" end }
    end
    local m = bubble.Manager.new({})
    m:show({ id = 21, app_name = "t", summary = "s", body = "",
             app_icon = "dialog-info", actions = {}, timeout = 0 })
    eq(resolved[1], "dialog-info")
    eq(surf_path, "/usr/share/icons/x.png")
    package.loaded["lib.images"] = nil
    package.preload["lib.icon_theme"] = nil
    package.preload["lib.images"] = nil
end)

spec("app_icon vacío o images rota: burbuja normal", function()
    local m = bubble.Manager.new({})
    m:show({ id = 22, app_name = "t", summary = "s", body = "",
             app_icon = "", actions = {}, timeout = 0 })
    eq(m.bubbles[22] ~= nil, true, "burbuja creada sin icono")
end)

spec("acciones: la altura crece con la fila de botones", function()
    local m = bubble.Manager.new({})
    m:show(item(1))
    local h_sin = wins[#wins].height
    wins[#wins] = nil
    m:show({ id = 2, app_name = "t", summary = "s", body = "",
             actions = { "ok", "Aceptar", "cancel", "Cancelar" }, timeout = 0 })
    local w = wins[#wins]
    eq(w.height > h_sin, true, "mas alta con botones")
end)

spec("clic en un botón dispara on_action con su clave", function()
    local fired = nil
    local m = bubble.Manager.new({}, { on_action = function(id, key)
        fired = { id, key }
    end })
    m:show({ id = 7, app_name = "t", summary = "s", body = "",
             actions = { "ok", "Aceptar", "cancel", "Cancelar" }, timeout = 0 })
    local w = wins[#wins]
    local btn_y = w.height - 2 * 24 - 12 + 12  -- top de botones + primera fila
    w.opts.on_mouse(20, btn_y, 1)
    eq(fired[1], 7, "id")
    eq(fired[2], "ok", "clave del botón")
    eq(m.bubbles[7], nil, "burbuja cerrada")
end)

spec("clic en el segundo botón dispara su clave", function()
    local fired = nil
    local m = bubble.Manager.new({}, { on_action = function(id, key)
        fired = key
    end })
    m:show({ id = 8, app_name = "t", summary = "s", body = "",
             actions = { "ok", "Aceptar", "cancel", "Cancelar" }, timeout = 0 })
    local w = wins[#wins]
    local btn_y = w.height - 24 - 12 + 12  -- segunda fila
    w.opts.on_mouse(20, btn_y, 1)
    eq(fired, "cancel")
end)

spec("clic en el cuerpo con acción default invoca default", function()
    local fired, dismissed = nil, false
    local m = bubble.Manager.new({}, {
        on_action = function(id, key) fired = key end,
        on_dismiss = function() dismissed = true end,
    })
    m:show({ id = 9, app_name = "t", summary = "s", body = "",
             actions = { "default", "Activar" }, timeout = 0 })
    local w = wins[#wins]
    w.opts.on_mouse(20, 20, 1)
    eq(fired, "default", "default invocada")
    eq(dismissed, false, "no fue dismiss")
end)

spec("clic en el cuerpo sin default es dismiss", function()
    local fired, dismissed = nil, false
    local m = bubble.Manager.new({}, {
        on_action = function(id, key) fired = key end,
        on_dismiss = function() dismissed = true end,
    })
    m:show({ id = 10, app_name = "t", summary = "s", body = "",
             actions = { "ok", "Aceptar" }, timeout = 0 })
    local w = wins[#wins]
    w.opts.on_mouse(20, 20, 1)
    eq(fired, nil, "sin acción")
    eq(dismissed, true, "dismiss")
end)

spec("más de 3 acciones: solo 3 botones", function()
    local m = bubble.Manager.new({})
    m:show({ id = 11, app_name = "t", summary = "s", body = "",
             actions = { "a", "A", "b", "B", "c", "C", "d", "D" }, timeout = 0 })
    local w = wins[#wins]
    -- altura: 3 botones (72) + padding extra, no 4 (96)
    eq(w.height - (12 + 20 + 12 + 12), 72, "tres filas de 24")
end)

print(("spec_bubble: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
