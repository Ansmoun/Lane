-- capture_notify.lua: posee org.freedesktop.Notifications, responde
-- por el servicio y vuelca el primer Notify crudo (hex + decodificado)
-- a /tmp/notify-raw.txt para depurar contra notify-send real.
package.path = "src/?.lua;src/?/init.lua;" .. package.path
local d = require("src.notify.dbus")
local svcmod = require("src.notify.service")

local real_unmarshal = d.unmarshal
local dump = io.open("/tmp/notify-raw.txt", "a")
d.unmarshal = function(data)
    local msg = real_unmarshal(data)
    if msg and msg.member == "Notify" then
        dump:write("== RAW ==" .. "\n")
        dump:write(data:gsub(".", function(ch)
            return string.format("%02x", ch:byte())
        end) .. "\n")
        dump:write("== SIG == " .. tostring(msg.signature) .. "\n")
        for i, v in ipairs(msg.body or {}) do
            local t = type(v)
            if t == "table" then
                local parts = {}
                for j, x in ipairs(v) do
                    if type(x) == "table" then
                        parts[#parts + 1] = "{" .. tostring(x[1]) .. ":" .. tostring(x[2]) .. "}"
                    else
                        parts[#parts + 1] = tostring(x)
                    end
                end
                dump:write(i .. "\ttable\t" .. table.concat(parts, " | ") .. "\n")
            else
                dump:write(i .. "\t" .. t .. "\t" .. tostring(v) .. "\n")
            end
        end
        dump:close()
        os.exit(0)
    end
    return msg
end

local c = d.connect()
if not c then print("NO-CONNECT"); os.exit(1) end
local ok = c:request_name("org.freedesktop.Notifications", 4)
print("NAME", ok)
local s = svcmod.new({})
svcmod.attach(s, c)
local t0 = os.clock()
while os.clock() - t0 < 20 do c:dispatch() end
print("TIMEOUT")
os.exit(1)
