-- spec_dbus.lua: specs del marshalling D-Bus (puro, sin X ni bus).
-- Uso: luajit tests/spec_dbus.lua
local dbus = require("src.notify.dbus")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("split de firma compuesta", function()
    local parts = dbus.split_signature("susv(ss)a{sv}")
    assert(#parts == 6, "6 partes, hay " .. #parts)
    eq(parts[1], "s"); eq(parts[2], "u"); eq(parts[3], "s")
    eq(parts[4], "v"); eq(parts[5], "(ss)"); eq(parts[6], "a{sv}")
end)

spec("array anidado", function()
    local parts = dbus.split_signature("a(sa{sv})ao")
    assert(#parts == 2)
    eq(parts[1], "a(sa{sv})"); eq(parts[2], "ao")
end)

spec("roundtrip escalares", function()
    local sig = "ybnqiuxtdsobg"
    local body = { 7, true, -300, 60000, -123456789, 4000000000, -5, 6,
                   3.14159, "hola", "/org/ruta", false, "sig-int" }
    local raw = dbus.marshal({ serial = 42, signature = sig, body = body })
    local msg = dbus.unmarshal(raw)
    assert(msg, "unmarshal fallo")
    eq(msg.serial, 42)
    eq(msg.signature, sig)
    local out = msg.body
    eq(out[1], 7, "y"); eq(out[2], true, "b"); eq(out[3], -300, "n")
    eq(out[4], 60000, "q"); eq(out[5], -123456789, "i"); eq(out[6], 4000000000, "u")
    assert(math.abs(out[9] - 3.14159) < 1e-9, "d")
    eq(out[10], "hola", "s"); eq(out[11], "/org/ruta", "o"); eq(out[12], false, "b"); eq(out[13], "sig-int", "g")
end)

spec("roundtrip struct + variant + dict", function()
    local sig = "(ii)a{sv}v"
    local body = {
        { 10, 20 },
        {
            { "unread-count", { "u", 5 } },
            { "body-markup", { "b", true } },
        },
        { "s", "variante" },
    }
    local raw = dbus.marshal({ serial = 1, signature = sig, body = body })
    local msg = dbus.unmarshal(raw)
    local out = msg.body
    eq(out[1][1], 10, "struct[1]"); eq(out[1][2], 20, "struct[2]")
    eq(out[2][1][1], "unread-count", "dict key 1")
    eq(out[2][1][2][2], 5, "variant u")
    eq(out[2][2][2][2], true, "variant b")
    eq(out[3][1], "s", "variant sig"); eq(out[3][2], "variante", "variant val")
end)

spec("campos de cabecera sobreviven", function()
    local raw = dbus.marshal({
        type = 1, serial = 9,
        path = "/org/freedesktop/Notifications",
        interface = "org.freedesktop.Notifications",
        member = "Notify",
        destination = "org.freedesktop.Notifications",
        signature = "susssasa{sv}i",
        body = { "app", 0, "", "resumen", "cuerpo", { "ok", "Aceptar" }, {}, 5000 },
    })
    local msg = dbus.unmarshal(raw)
    eq(msg.path, "/org/freedesktop/Notifications")
    eq(msg.interface, "org.freedesktop.Notifications")
    eq(msg.member, "Notify")
    eq(msg.destination, "org.freedesktop.Notifications")
    assert(msg.body[6] and msg.body[6][1] == "ok", "actions array")
end)

spec("longitud de mensaje coincide con marshalled", function()
    local raw = dbus.marshal({ serial = 3, interface = "x.y", member = "Z" })
    local total = dbus.message_length(raw)
    eq(total, #raw, "message_length")
end)

spec("alineacion del cuerpo (offsets correctos)", function()
    -- signature "y u": byte en offset 0, u32 en offset 4
    local raw = dbus.marshal({ serial = 1, signature = "yu", body = { 1, 2 } })
    -- cabecera fija 16 + fields array + pad 8 + body
    local msg = dbus.unmarshal(raw)
    eq(msg.body[1], 1, "y"); eq(msg.body[2], 2, "u tras padding")
end)

print(("spec_dbus: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
