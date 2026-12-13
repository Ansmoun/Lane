-- tests/spec_workspaces.lua — specs del widget workspaces de lane-bar
-- (píldoras de escritorios EWMH). Stubs de FFI: pty/cairo/pango/xcb
-- y del árbol lib.widgets; solo se ejercita la lógica del widget.
--
-- Uso: ./run tests/spec_workspaces.lua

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

-- ── stubs ───────────────────────────────────────────────────────

package.preload["lib.widgets"] = function()
    local W = {}
    W.Text = {}; W.Group = {}; W.Button = {}
    function W.Text.new(o) return { set_color = function() end } end
    function W.Group.new(o) return {} end
    function W.Button.new(o) return {} end
    return W
end

package.preload["lib.cairo"] = function()
    local C = {}
    function C.set_rgb() end
    function C.set_rgba() end
    function C.rectangle() end
    function C.rounded_rect() end
    function C.fill() end
    function C.paint() end
    function C.stroke() end
    function C.set_line_width() end
    function C.save() end
    function C.restore() end
    function C.clip() end
    function C.draw_surface() end
    return C
end

package.preload["lib.pango"] = function()
    local P = {}
    function P.measure(text, font) return #(text or "") * 6, 12 end
    function P.draw_text() end
    return P
end

package.preload["lib.svg"] = function()
    return { load = function() return nil end }
end

package.preload["lib.xcb"] = function()
    return { EVENT = {}, CONFIG = {} }
end

package.preload["bar.popups"] = function()
    return { init = function() end, set_window = function() end,
             ancla = function() return 0 end,
             open_slider = function() end, close = function() end }
end

package.preload["lib.data"] = function()
    return setmetatable({}, { __index = function() return {} end })
end

local widgets = require("bar.widgets")

local T = { fg_rgb = { 0.9, 0.9, 0.9 }, accent_rgb = { 0.85, 0.6, 0.1 },
            separator_rgb = { 0.3, 0.3, 0.3 } }

-- ewmh fake: 3 escritorios, nombres, activo = 1 (0-based).
local switches = {}
local function make_ewmh()
    switches = {}
    return {
        atoms = { _NET_CURRENT_DESKTOP = 1, _NET_NUMBER_OF_DESKTOPS = 2,
                  _NET_DESKTOP_NAMES = 3 },
        desktop_count = function() return 3 end,
        desktop_names = function() return { "web", "code", "misc" } end,
        current_desktop = function() return 1 end,
        set_current_desktop = function(_, n) switches[#switches + 1] = n end,
        subscribe = function() return 7 end,
        unsubscribe = function() end,
    }
end

-- ── specs ───────────────────────────────────────────────────────

spec("sin ewmh en ctx: widget vacío, start/stop seguros", function()
    local res = widgets.workspaces(T, nil, {})
    assert(type(res.start) == "function")
    assert(type(res.stop) == "function")
    res.start(); res.stop()
end)

spec("sync: 3 escritorios, nombres y activo desde ewmh", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    eq(w.count, 3)
    eq(w.names[2], "code")
    eq(w.active, 1, "índice 0-based crudo")
    res.stop()
end)

spec("geometría: askMinMax suma ancho de 3 píldoras + gaps", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    -- píldora = 8*2 + len*6; nombres 3/4/4 → 34, 40, 40 = 114 + 2 gaps = 122
    local minw, minh = w:askMinMax(0, 0, 9999, 9999)
    eq(minw, 122, "ancho total")
    eq(minh, 16, "alto de píldora")
end)

spec("click en la 2ª píldora pide desktop 1 (0-based)", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    w:layout(0, 0, 122, 16)
    -- píldoras centradas: total 122 en ancho 122 → x desde 0.
    -- p1: x 0..34; gap 4; p2: x 38..78; p3: 82..122.
    w:on_mouse_press(58, 8, 1)
    eq(#switches, 1, "un switch")
    eq(switches[1], 1, "desktop 1 (0-based)")
end)

spec("click con botón que no es 1 no cambia de desktop", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    w:layout(0, 0, 122, 16)
    w:on_mouse_press(58, 8, 3)
    eq(#switches, 0)
end)

spec("degrade: sin desktops el widget colapsa a 0", function()
    local ewmh = make_ewmh()
    ewmh.desktop_count = function() return nil end
    local res = widgets.workspaces(T, nil, { ewmh = ewmh })
    local w = res.widget
    res.start()
    eq(w.count, 0)
    local minw = w:askMinMax(0, 0, 9999, 9999)
    eq(minw, 0, "ancho 0 sin escritorios")
end)

spec("rueda: siguiente y anterior con wrap", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    -- El widget lee self.active (el WM lo actualiza por suscripción);
    -- el fake no cambia current_desktop, así que la secuencia parte
    -- siempre de active=1.
    w:on_wheel(5)  -- siguiente: 1 -> 2
    w:on_wheel(4)  -- anterior: 1 -> 0
    eq(switches[1], 2, "siguiente")
    eq(switches[2], 0, "anterior")
    -- Wrap: el WM ya movió el activo a 0 (primer escritorio); ir
    -- hacia atrás envuelve al último.
    w.active = 0
    w:on_wheel(4)
    eq(switches[3], 2, "wrap hacia atrás")
end)

spec("rueda: sin activo o sin desktops es no-op", function()
    local res = widgets.workspaces(T, nil, { ewmh = make_ewmh() })
    local w = res.widget
    res.start()
    w.active = nil
    w:on_wheel(5)
    eq(#switches, 0, "sin activo")
    w.count = 0
    w.active = 0
    w:on_wheel(5)
    eq(#switches, 0, "sin desktops")
end)

print(("spec_workspaces: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
