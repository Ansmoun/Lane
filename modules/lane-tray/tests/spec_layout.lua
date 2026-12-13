-- spec_layout.lua: geometría del systray (puro, sin X).
-- Uso: luajit tests/spec_layout.lua
local L = require("src.tray.layout")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("slot_x: primera posición es pad", function()
    eq(L.slot_x(1, 22, 4, 4), 4)
end)

spec("slot_x: avance icon+gap", function()
    eq(L.slot_x(3, 22, 4, 4), 4 + 2 * 26)
end)

spec("ancho con 0 iconos", function()
    eq(L.strip_width(0, 22, 4, 4), 30)
end)

spec("ancho con n iconos: 2*pad + n*icon + (n-1)*gap", function()
    eq(L.strip_width(3, 22, 4, 4), 8 + 66 + 8)
end)

spec("alto: icon + 2*pad", function()
    eq(L.strip_height(22, 4), 30)
end)

spec("top-right: pegado al borde con margen", function()
    eq(L.top_right_x(1280, 90, 4), 1186)
end)

spec("top-right: margen 0", function()
    eq(L.top_right_x(1280, 90, 0), 1190)
end)

print(("spec_layout: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
