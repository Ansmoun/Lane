-- spec_keys.lua: enrutado de teclado de tab.lua (puro, sin X ni Cairo).
-- Stubea widgets/canvas/images y usa src.viewer.state real; verifica que
-- cada tecla cae en el método correcto del estado.
-- Uso: ./run tests/spec_keys.lua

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

os.execute("rm -rf /tmp/iv-keys && mkdir -p /tmp/iv-keys")
for _, n in ipairs({ "b.jpg", "a.png", "c.webp", "leeme.txt" }) do
    local f = io.open("/tmp/iv-keys/" .. n, "w"); f:write("x"); f:close()
end

package.loaded["lib.area"] = { new = function() return {} end }
package.loaded["lib.widgets.group"] = {
    new = function() return {} end,
}
package.loaded["lib.widgets.gallery"] = {
    new = function() return { set_selected = function() end } end,
}
package.loaded["lib.images"] = {
    surface = function() return nil end,
    lru_new = function() return nil end,
}
package.loaded["lib.fs"] = {
    exists  = function(p) return pcall(function() return io.open(p) and true end) end,
    is_file = function(p) local f = io.open(p, "r"); if f then f:close() return true end return false end,
}
package.loaded["lib.uri"] = { md5 = function() return nil end }
package.loaded["lib.log"] = { info = function() end, warn = function() end }
package.loaded["src.viewer.canvas"] = {
    new = function(c) return { damage = function() end,
        prefetch_neighbors = function() end } end,
}

local tab = require("tab")

local t = tab.new({}, { fg_rgb = { 1, 1, 1 } }, { dir = "/tmp/iv-keys" })
local st = t.state

local function press(name)
    return t.on_key({ pressed = true, name = name })
end

spec("lista solo imágenes y arranca en la 1ª", function()
    eq(st:count(), 3, "a.png b.jpg c.webp")
    eq(st:current(), "/tmp/iv-keys/a.png")
end)

spec("Right/Next navegan con wrap", function()
    eq(press("Right"), true)
    eq(st:current(), "/tmp/iv-keys/b.jpg")
    eq(press("Next"), true)
    eq(st:current(), "/tmp/iv-keys/c.webp")
    eq(press("Right"), true)
    eq(st:current(), "/tmp/iv-keys/a.png", "wrap al inicio")
end)

spec("Left/Prior navegan hacia atrás", function()
    eq(press("Left"), true)
    eq(st:current(), "/tmp/iv-keys/c.webp", "wrap al final")
    eq(press("Prior"), true)
    eq(st:current(), "/tmp/iv-keys/b.jpg")
end)

spec("Plus/Minus ajustan zoom dentro de clamps", function()
    st.zoom = nil
    eq(press("Plus"), true)
    eq(st.zoom, 1.25, "zoom tras Plus")
    eq(press("KP_Subtract"), true)
    eq(math.floor(st.zoom * 100 + 0.5), 100, "vuelve a 1.0")
end)

spec("0 vuelve a fit", function()
    press("Plus")
    eq(press("0"), true)
    eq(st.zoom, nil, "zoom_fit limpia el zoom")
end)

spec("r rota en pasos de 90", function()
    local before = st.rotation or 0
    eq(press("r"), true)
    eq((st.rotation or 0) % 360, (before + 90) % 360, "+90 grados")
end)

spec("tecla no ligada devuelve false", function()
    eq(press("F5"), false)
end)

print(("spec_keys: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
