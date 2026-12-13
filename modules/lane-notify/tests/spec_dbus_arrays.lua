-- spec_dbus_arrays.lua — regresión del issue #12 (Central-):
-- libdbus alinea el final de un array vacío con la alineación de su
-- elemento (8 para a{sv}); sin ese padding, el expire_timeout de Notify
-- se leía 0 (persistente) y nada expiraba. Reproduce los bytes reales
-- capturados del bus (dbus-send → dbus-daemon → notifyd).
-- Uso: ./run tests/spec_dbus_arrays.lua

local dbus = require("src.notify.dbus")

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

-- Mensaje Notify real del bus (hex, little-endian): summary "A",
-- body "cuerpo de prueba", actions/hints vacíos, expire_timeout 2000.
local HEX = "6c0100014400000002000000ad00000001016f001e0000002f6f72672f667265"
    .. "656465736b746f702f4e6f74696669636174696f6e730000020173001d000000"
    .. "6f72672e667265656465736b746f702e4e6f74696669636174696f6e73000000"
    .. "03017300060000004e6f746966790000060173001d0000006f72672e66726565"
    .. "6465736b746f702e4e6f74696669636174696f6e73000000080167000d737573"
    .. "73736173617b73767d6900000000000007017300040000003a312e3100000000"
    .. "0100000074000000000000000000000000000000010000004100000010000000"
    .. "63756572706f2064652070727565626100000000000000000000000000000000"
    .. "d0070000"
local function unhex(h)
    local out = {}
    for i = 1, #h, 2 do
        out[#out + 1] = tonumber(h:sub(i, i + 1), 16)
    end
    return string.char(unpack(out))
end

spec("bytes reales del bus: expire_timeout=2000 con a{sv} vacío", function()
    local m = dbus.unmarshal(unhex(HEX))
    eq(m.member, "Notify", "member")
    eq(m.body and m.body[4], "A", "summary")
    eq(m.body and m.body[5], "cuerpo de prueba", "body")
    eq(m.body and m.body[8], 2000, "expire_timeout")
end)

spec("roundtrip propio: array vacío queda alineado a su elemento", function()
    local wire = dbus.marshal({ type = 1, serial = 7, path = "/x",
        interface = "org.freedesktop.Notifications", member = "Notify",
        destination = "org.freedesktop.Notifications", sender = ":1.5",
        signature = "susssasa{sv}u",
        body = { "t", 0, "", "A", "cuerpo de prueba", {}, {}, 2000 } })
    local m = dbus.unmarshal(wire)
    eq(type(m.body[6]) == "table" and #m.body[6] == 0, true,
        "actions vacío")
    eq(m.body[8], 2000, "expire_timeout tras roundtrip")
end)

spec("array 'as' vacío también alinea a 4 (sin cambios de conducta)", function()
    local wire = dbus.marshal({ type = 1, serial = 8, path = "/x",
        interface = "org.freedesktop.Notifications", member = "Notify",
        signature = "sassasu",
        body = { "x", {}, "s", {}, 1500 } })
    local m = dbus.unmarshal(wire)
    eq(m.body[3], "s", "string entre arrays")
    eq(m.body[5], 1500, "uint final")
end)

print(("spec_dbus_arrays: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
