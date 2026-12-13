-- spec_edit.lua: apertura y guardado del editor (sin X).
-- Uso: ./run tests/spec_edit.lua
local tabmod = require("tab")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("abre archivo y expone el contenido", function()
    local tab = tabmod.new(nil, { fg_rgb = {1,1,1} }, { path = "/tmp/edit-test.txt" })
    eq(tab.textarea:get_text(), "linea uno\nlinea dos\nbuscar aqui\n")
    eq(tab.is_dirty(), false)
end)

spec("editar marca dirty y save persiste", function()
    local p = "/tmp/edit-save-test.txt"
    local f = io.open(p, "w"); f:write("v1"); f:close()
    local tab = tabmod.new(nil, { fg_rgb = {1,1,1} }, { path = p })
    local ta = tab.textarea
    ta.cur_l = 1; ta.cur_c = 3; ta:move_end()
    ta:newline(); ta:insert_char("e"); ta:insert_char("d")
    eq(tab.is_dirty(), true)
    tab.save()
    local f = io.open(p, "r"); local out = f:read("*a"); f:close()
    eq(out, "v1\ned")
    eq(tab.is_dirty(), false)
end)

spec("archivo inexistente: arranca vacío sin crash", function()
    local tab = tabmod.new(nil, { fg_rgb = {1,1,1} }, { path = "/no/existe.txt" })
    eq(tab.textarea:get_text(), "")
end)

print(("spec_edit: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
