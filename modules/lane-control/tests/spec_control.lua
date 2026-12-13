-- tests/spec_control.lua — specs de lane-control (modelo puro).
-- Uso: ./run tests/spec_control.lua

local model = require("src.control.model")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

local SCHEMA = {
    ["bar.enabled"] = "boolean",
    ["bar.theme"] = "string",
    ["launcher.gap"] = "number",
    ["launcher.size"] = "table",
    ["theme.palette"] = "string?",
}

spec("sections: única y theme primero", function()
    local secs = model.sections(SCHEMA)
    eq(secs[1], "theme")
    eq(#secs, 3, "bar, launcher, theme")
    for i = 2, #secs - 1 do assert(secs[i] < secs[i + 1], "orden alfabético") end
end)

spec("keys_of_section: filtra y marca read_only", function()
    local ks = model.keys_of_section(SCHEMA, "launcher")
    eq(#ks, 2)
    eq(ks[1].path, "launcher.gap")
    eq(ks[2].path, "launcher.size")
    eq(ks[2].read_only, true)
    eq(ks[1].read_only, false)
end)

spec("adjust: boolean toggle", function()
    eq(model.adjust(false, "boolean", nil), true)
    eq(model.adjust(true, "boolean?", nil), false)
end)

spec("adjust: number con paso y clamp >= 0", function()
    eq(model.adjust(8, "number", -1), 7)
    eq(model.adjust(0, "number", -1), 0, "no baja de 0")
    eq(model.adjust(0.5, "number", 1), 1.0, "paso 0.5 para valores < 2")
    eq(model.adjust(nil, "number", nil), 1, "default nil -> 1")
end)

spec("adjust: string cicla opciones conocidas", function()
    local opts = { "png", "jpg" }
    eq(model.adjust("png", "string", nil, opts), "jpg")
    eq(model.adjust("jpg", "string", nil, opts), "png")
    eq(model.adjust("raro", "string", nil, opts), "png", "valor fuera -> primera")
end)

spec("adjust: string sin opciones queda igual (edición libre)", function()
    eq(model.adjust("algo", "string?", nil, nil), "algo")
end)

spec("options_for: KNOWN y paletas inyectadas", function()
    assert(#model.options_for("bar.visibility") == 3)
    assert(#model.options_for("theme.palette", { "nord", "ayu" }) == 2)
    eq(model.options_for("theme.palette", nil), nil)
end)

spec("fmt: legible por tipo", function()
    eq(model.fmt(nil), "(nil)")
    eq(model.fmt(true), "true")
    eq(model.fmt(23), "23")
    eq(model.fmt("dock"), '"dock"')
    eq(model.fmt({}), "(tabla)")
end)

spec("schema_from_config: deriva de DEFAULTS + suplemento", function()
    local sch = model.schema_from_config({})
    eq(sch["bar.enabled"], "boolean")
    eq(sch["screenshot.delay_ms"], "number")
    eq(sch["theme.palette"], "string?", "default nil viene del suplemento")
    assert(sch["launcher.size"], "launcher.size presente")
end)

spec("default_of: valor por defecto por ruta", function()
    eq(model.default_of("screenshot.delay_ms"), 0, "delay_ms default 0")
    eq(model.default_of("no.existe"), nil)
    eq(model.default_of(nil), nil)
end)

print(("spec_control: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
