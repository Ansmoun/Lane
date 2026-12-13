-- spec_service.lua: specs del servicio de notificaciones (puro, sin X ni bus).
-- Uso: luajit tests/spec_service.lua
local service = require("src.notify.service")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("notificacion basica: id secuencial y on_show", function()
    local shown = {}
    local svc = service.new({ on_show = function(item) shown[#shown + 1] = item.id end })
    local id1 = svc:notify({ summary = "uno" })
    local id2 = svc:notify({ summary = "dos" })
    eq(id1, 1); eq(id2, 2)
    eq(#shown, 2); eq(svc:count(), 2)
    eq(svc:get(id1).summary, "uno")
end)

spec("campos por defecto (app_icon, body, actions, hints)", function()
    local svc = service.new()
    local id = svc:notify({ summary = "s" })
    local it = svc:get(id)
    eq(it.app_name, ""); eq(it.app_icon, ""); eq(it.body, "")
    local n_act = 0; for _ in pairs(it.actions) do n_act = n_act + 1 end
    eq(n_act, 0)
end)

spec("expire_timeout: -1 usa default, 0 persiste", function()
    local svc = service.new({ default_timeout = 100 })
    local id1 = svc:notify({ summary = "a", expire_timeout = -1 })
    local id2 = svc:notify({ summary = "b", expire_timeout = 0 })
    eq(svc:get(id1).timeout, 100)
    eq(svc:get(id2).timeout, 0)
    svc:tick(service.monotonic_now() + 1)
    eq(svc:count(), 1, "solo la persistente queda")
    eq(svc:get(id2).summary, "b")
end)

spec("expiracion por tick cierra con reason=1", function()
    local svc = service.new({ default_timeout = 50 })
    local closed = {}
    svc.on_close = function(item, reason) closed[#closed + 1] = { id = item.id, reason = reason } end
    local id = svc:notify({ summary = "x" })
    local out = svc:tick(service.monotonic_now() + 0.06)
    eq(#out, 1); eq(out[1], id)
    eq(closed[1].reason, service.REASON.EXPIRED)
    eq(svc:get(id), nil)
end)

spec("replaces_id actualiza sin nuevo id ni on_show", function()
    local shows, updates = 0, 0
    local svc = service.new({ on_show = function() shows = shows + 1 end,
                              on_update = function() updates = updates + 1 end })
    local id1 = svc:notify({ summary = "uno" })
    local id2 = svc:notify({ summary = "dos", replaces_id = id1 })
    eq(id2, id1, "reutiliza el id")
    eq(shows, 1, "un solo show")
    eq(updates, 1, "un update")
    eq(svc:count(), 1)
    eq(svc:get(id1).summary, "dos")
end)

spec("replaces_id inexistente crea nueva", function()
    local svc = service.new()
    local id = svc:notify({ summary = "n", replaces_id = 999 })
    eq(id, 1, "id nuevo, ignora el replaces_id fantasma")
    eq(svc:count(), 1)
end)

spec("presion max_visible: expulsa la mas vieja con reason=1", function()
    local svc = service.new({ max_visible = 3 })
    local closed = {}
    svc.on_close = function(item, reason) closed[#closed + 1] = { id = item.id, reason = reason } end
    local a = svc:notify({ summary = "a" })
    svc:notify({ summary = "b" })
    local c = svc:notify({ summary = "c" })
    local d = svc:notify({ summary = "d" })
    eq(svc:count(), 3)
    eq(svc:get(a), nil, "la mas vieja fuera")
    eq(closed[1].id, a)
    eq(closed[1].reason, service.REASON.EXPIRED)
    assert(svc:get(d), "la nueva queda")
end)

spec("close con id desconocido devuelve nil", function()
    local svc = service.new()
    eq(svc:close(42), nil)
end)

spec("close explicito: reason por defecto 3 y quita del orden", function()
    local svc = service.new()
    local reasons = {}
    svc.on_close = function(item, reason) reasons[#reasons + 1] = reason end
    local id = svc:notify({ summary = "z" })
    local item = svc:close(id)
    eq(item.id, id)
    eq(reasons[1], service.REASON.CLOSED)
    eq(svc:count(), 0)
end)

spec("tick no cierra dos veces la misma notificacion", function()
    local svc = service.new({ default_timeout = 10 })
    local n = 0
    svc.on_close = function() n = n + 1 end
    svc:notify({ summary = "t" })
    svc:tick(service.monotonic_now() + 1)
    svc:tick(service.monotonic_now() + 2)
    eq(n, 1)
end)

spec("server_information y capabilities del spec", function()
    local name, vendor, version, specv = service.server_information()
    eq(name, "lane-notify"); eq(vendor, "Lane")
    assert(specv == "1.2", "spec version 1.2")
    local caps = service.capabilities()
    local has = {}
    for _, c in ipairs(caps) do has[c] = true end
    assert(has["actions"] and has["body"] and has["body-markup"], "capabilities del spec")
end)

print(("spec_service: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
