-- tests/spec_viewer.lua: specs del estado del visor (puro, sin X).
-- Uso: luajit tests/spec_viewer.lua
local S = require("src.viewer.state")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("navegación con wrap-around", function()
    local st = S.new({ "a", "b", "c" })
    st:next(); eq(st.idx, 2)
    st:next(); st:next(); eq(st.idx, 1, "wrap al final")
    st:prev(); eq(st.idx, 3, "wrap al inicio")
end)

spec("set_index hace wrap y limpia el pan", function()
    local st = S.new({ "a", "b" })
    st:pan(50, 30)
    st:set_index(2)
    eq(st.pan_x, 0); eq(st.pan_y, 0)
    st:set_index(99)
    eq(st.idx, 1, "99 fuera de rango -> wrap a 1")
end)

spec("zoom con clamps [0.1, 8]", function()
    local st = S.new({ "a" })
    st:zoom_abs(100)
    eq(st.zoom, 8.0, "tope superior")
    st:zoom_abs(0.001)
    eq(st.zoom, 0.1, "piso")
    st:zoom_fit()
    eq(st.zoom, nil, "fit = nil")
    for _ = 1, 40 do st:zoom_out() end
    eq(st.zoom, 0.1)
    for _ = 1, 40 do st:zoom_in() end
    eq(st.zoom, 8.0)
end)

spec("rotación en pasos de 90 con módulo", function()
    local st = S.new({ "a" })
    st:rotate(); st:rotate(); st:rotate(); st:rotate()
    eq(st.rotation, 0)
    st:rotate()
    eq(st.rotation, 90)
end)

spec("fit_zoom respeta la rotación de 90/270", function()
    local z0 = S.fit_zoom(2000, 1000, 800, 400, 0)
    eq(math.floor(z0 * 100), 40, "encaja por ancho")
    local z90 = S.fit_zoom(2000, 1000, 800, 400, 90)
    eq(math.floor(z90 * 100), 20, "rotada: dims 1000x2000 en 800x400 -> 0.2")
end)

spec("draw_rect centra y aplica pan/zoom", function()
    local st = S.new({ "a" })
    local x, y, w, h = S.draw_rect(100, 50, 400, 400, st)
    eq(math.floor(w), 400); eq(math.floor(h), 200)
    eq(x, 0); eq(math.floor(y), 100)
    st:pan(10, -20)
    x, y = S.draw_rect(100, 50, 400, 400, st)
    eq(x, 10); eq(math.floor(y), 80)
end)

spec("on_change se dispara al navegar", function()
    local fired = 0
    local st = S.new({ "a", "b", "c" }, { on_change = function() fired = fired + 1 end })
    st:next(); st:next()
    eq(fired, 2)
    st:set_index(3)  -- ya está en 3: sin cambio real
    eq(fired, 2)
end)

spec("start respeta el índice inicial válido", function()
    local st = S.new({ "a", "b", "c" }, { start = 2 })
    eq(st.idx, 2)
    local st2 = S.new({ "a" }, { start = 9 })
    eq(st2.idx, 1, "fuera de rango -> 1")
end)

print(("spec_viewer: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
