-- spec_widgets_config.lua: specs de bar.widgets_config (puro, sin X).
-- Uso: ./run tests/spec_widgets_config.lua
local wc = require("src.bar.widgets_config")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("user nil => base tal cual", function()
    local base = { right = { "clock" }, style = "arrow" }
    eq(wc.apply(base, nil), base)
    eq(wc.apply(base, "no-soy-tabla"), base)
end)

spec("lado definido reemplaza; los demás conservan el tema", function()
    local base = { left = { "menu" }, center = { "title" }, right = { "net", "mem", "clock" } }
    local out = wc.apply(base, { right = { "vol", "bat" } })
    eq(#out.right, 2); eq(out.right[1], "vol"); eq(out.right[2], "bat")
    eq(#out.left, 1);  eq(out.left[1], "menu")
    eq(#out.center, 1); eq(out.center[1], "title")
end)

spec("lado vacío ({}): quita todos los widgets de ese lado", function()
    local base = { right = { "clock" } }
    local out = wc.apply(base, { right = {} })
    eq(#out.right, 0)
end)

spec("entradas toggle_group se copian tal cual", function()
    local g = { toggle_group = "sys", widgets = { "cpu", "mem" } }
    local out = wc.apply({ right = {} }, { right = { g, "clock" } })
    eq(out.right[1], g)
    eq(out.right[2], "clock")
end)

spec("base no mutada", function()
    local base = { right = { "net", "mem" } }
    wc.apply(base, { right = { "clock" } })
    eq(#base.right, 2); eq(base.right[1], "net")
end)

spec("user sin lados válidos (claves sueltas) => base", function()
    local base = { right = { "clock" } }
    eq(wc.apply(base, { widgets = "x" }), base)
    eq(wc.apply(base, { left = "no-lista" }), base)
end)

spec("spec completo: otros campos del tema se preservan", function()
    local base = { right = { "clock" }, height = 30, style = "arrow", fg_mode = "auto" }
    local out = wc.apply(base, { left = { "menu" } })
    eq(out.height, 30); eq(out.style, "arrow"); eq(out.fg_mode, "auto")
    eq(#out.left, 1); eq(out.left[1], "menu")
end)

print(("spec_widgets_config: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
