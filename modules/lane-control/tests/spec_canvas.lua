-- tests/spec_canvas.lua — specs del Canvas de lane-control (clic y cache).
-- Canvas con stubs de widgets/cairo/pango/config/theme/log:
-- corre sin X11. Uso: ./run tests/spec_canvas.lua

local function stub(name, tbl) package.preload[name] = function() return tbl end end

local writes = {}
local CFG = { theme = { palette = "nord" }, screenshot = { delay_ms = 0 } }
stub("lib.widgets", { Group = { new = function() return {} end } })
stub("lib.cairo", setmetatable({}, { __index = function() return function() end end }))
stub("lib.pango", { draw_text = function() end,
                    measure = function(t) return #t * 7, 14 end })
stub("lib.helpers.graphics", { hex_to_rgba = function(hex)
    local n = tonumber(hex:match("^#(%x%x%x%x%x%x)"), 16) or 0
    return math.floor(n / 65536) % 256 / 255,
           math.floor(n / 256) % 256 / 255, n % 256 / 255, 1
end })
stub("lib.config", {
    get = function() return CFG end,
    write = function(path, v)
        writes[#writes + 1] = { path = path, value = v }
        local a, b = path:match("([^%.]+)%.([^%.]+)")
        CFG[a] = CFG[a] or {}
        CFG[a][b] = v
        return true
    end,
    reload = function() end,
})
stub("lib.theme", { PALETTE_DIR = "/tmp/spec-palettes" })
stub("lib.log", { info = function() end, warn = function() end })

local Canvas = require("tab").Canvas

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

local SCHEMA = {
    ["theme.palette"]     = "string?",
    ["screenshot.delay_ms"] = "number",
}

-- fixtures: paletas nord y dracula en dir temporal
os.execute("mkdir -p /tmp/spec-palettes")
for name, accent in pairs({ nord = "#88c0d0", dracula = "#bd93f9" }) do
    local f = io.open("/tmp/spec-palettes/" .. name .. ".lua", "w")
    f:write("return { colors = { bg = '#111111', accent = '" .. accent
        .. "' } }")
    f:close()
end
local NAMES = { "dracula", "nord" }  -- orden de theme.list_palettes stub

local ROW_H = 26
local ROW2 = ROW_H + 2  -- primera fila del catálogo tras las claves

local function make()
    writes = {}
    local c = Canvas.new { theme = {}, schema = SCHEMA }
    c:layout(0, 0, 640, 320)
    return c
end

spec("1er clic en theme.palette despliega el catálogo", function()
    local c = make()
    c:on_mouse_press(300, 20, 1)
    eq(c.key_idx, 1, "fila 1 seleccionada")
    eq(c.picker_open, true, "picker abierto")
    eq(#writes, 0, "sin escritura aún")
end)

spec("2do clic en theme.palette cierra el catálogo", function()
    local c = make()
    c:on_mouse_press(300, 20, 1)
    c:on_mouse_press(300, 20, 1)
    eq(c.picker_open, false, "picker cerrado")
    eq(#writes, 0, "sin escritura")
end)

spec("clic en fila del catálogo aplica la paleta", function()
    local c = make()
    c.palette_names = function() return NAMES end
    c:on_mouse_press(300, 20, 1)          -- abre picker
    c:on_mouse_press(300, 12 + ROW2, 1)   -- fila 1 del catálogo
    eq(#writes, 1, "una escritura")
    eq(writes[1].path, "theme.palette", "clave escrita")
    eq(writes[1].value, NAMES[1], "paleta aplicada")
    eq(c.picker_open, false, "picker cerrado tras aplicar")
end)

spec("clic en fila del catálogo fuera de rango no escribe", function()
    local c = make()
    c.palette_names = function() return NAMES end
    c:on_mouse_press(300, 20, 1)
    c:on_mouse_press(300, 12 + 26 * 9, 1)  -- fila 8: fuera
    eq(#writes, 0, "sin escritura")
    eq(c.picker_open, true, "picker sigue abierto")
end)

spec("clic que cae fuera de filas no hace nada", function()
    local c = make()
    c:on_mouse_press(300, 999, 1)
    eq(#writes, 0, "sin escrituras")
    eq(c.key_idx, 1, "selección intacta")
end)

spec("botón distinto de 1 ignorado", function()
    local c = make()
    c:on_mouse_press(300, 20, 3)
    eq(#writes, 0, "sin escrituras")
end)

spec("clic en fila de número aplica el camino número", function()
    local c = make()
    c.sec_idx = 2  -- sección "screenshot"
    c:on_mouse_press(300, 14, 1)  -- fila 1 de la sección
    eq(writes[1].path, "screenshot.delay_ms", "clave número")
    eq(writes[1].value, 1, "0 -> 1")
end)

spec("palette_colors carga y cachea", function()
    local c = make()
    local cols = c:palette_colors("nord")
    eq(cols.accent, "#88c0d0", "color de la fixture")
    eq(c._pal_cache.nord ~= nil, true, "queda en cache")
    eq(c:palette_colors("fantasma"), nil, "inexistente -> nil")
    eq(c._pal_cache.fantasma, false, "inexistente cacheado como false")
end)

spec("apply de theme.palette invalida el cache", function()
    local c = make()
    c:palette_colors("nord")
    c:apply("theme.palette", "dracula")
    eq(c._pal_cache.nord, nil, "cache vaciado")
end)

spec("tecla p en theme.palette alterna el catálogo", function()
    local c = make()
    c:on_key({ pressed = true, name = "p" })
    eq(c.picker_open, true, "abierto con p")
    c:on_key({ pressed = true, name = "p" })
    eq(c.picker_open, false, "cerrado con p otra vez")
end)

spec("tecla p fuera de theme.palette escribe el carácter", function()
    local c = make()
    c.sec_idx = 2  -- screenshot.delay_ms es number; p no debe abrir nada
    c:on_key({ pressed = true, name = "p" })
    eq(c.picker_open, false, "catálogo no abierto")
end)

print(("spec_canvas: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
