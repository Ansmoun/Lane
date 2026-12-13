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

print(("spec_bubble: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
