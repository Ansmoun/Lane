-- spec_dbus_live.lua: integración contra un dbus-daemon REAL.
-- Uso (una llamada bash):
--   dbus-daemon --session --address=unix:path=/tmp/dbus-spec-bus &
--   export DBUS_SESSION_BUS_ADDRESS=unix:path=/tmp/dbus-spec-bus
--   luajit tests/spec_dbus_live.lua &   # este proceso
--   dbus-send --session --print-reply --dest=org.lane.Spec \
--     /org/lane/Spec org.lane.Spec.Add int32:2 int32:3
-- Este script: Hello, RequestName org.lane.Spec, atiende Add (ii->i)
-- y Quit; sale 0 si Add devolvió 5 vía dbus-send (lo verifica el
-- llamador con --print-reply) y si recibió Quit.
local dbus = require("src.notify.dbus")

local conn, err = dbus.connect()
if not conn then
    io.stderr:write("no conecta: " .. tostring(err) .. "\n")
    os.exit(1)
end
print("HELLO-OK " .. tostring(conn.unique_name))

local ok = conn:request_name("org.lane.Spec", 4)
if not ok then
    io.stderr:write("request_name fallo\n")
    os.exit(1)
end
print("NAME-OK")

local answered, quit = false, false
conn:on("org.lane.Spec", function(msg)
    if msg.type == dbus.MSG.METHOD_CALL and msg.member == "Add" then
        conn:reply(msg, "i", { msg.body[1] + msg.body[2] })
        answered = true
    elseif msg.type == dbus.MSG.METHOD_CALL and msg.member == "Quit" then
        conn:reply(msg, "", {})
        quit = true
    end
end)

local deadline = os.clock() + 8
while os.clock() < deadline and not quit do
    conn:dispatch()
end
conn:close()
print("ANSWERED=" .. tostring(answered))
os.exit(answered and 0 or 1)
