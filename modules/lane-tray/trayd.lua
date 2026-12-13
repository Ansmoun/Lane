-- trayd.lua: daemon de systray XEmbed de Lane.
--
--   ./run trayd.lua                 -- tira en la esquina superior
--   ./run trayd.lua --icon-size 22 --margin 4 --y 0
--
-- Adquiere _NET_SYSTEM_TRAY_S0, anuncia MANAGER y embebe los iconos
-- que pidan dock. El click lo reciben los iconos (ventanas hijas).
-- Sale cuando un cliente le manda _LANE_TRAY_QUIT (pruebas) o por
-- --timeout-s (seguridad, alarma SIGALRM).

local ffi = require("ffi")
local bit = require("bit")
local xcb = require("lib.xcb")
local log = require("lib.log")
local host_mod = require("src.tray.host")
local extra  = require("src.tray.xcb_extra")

-- alarm() no está en los cdef de LaneTK; declararla aquí (guardada).
if not pcall(function() return ffi.C.alarm end) then
    ffi.cdef[[ unsigned int alarm(unsigned int seconds); ]]
end

local opts = { icon_size = 22, margin = 4, pad = 4, gap = 4, y = 0 }
for _, a in ipairs(arg or {}) do
    local v
    v = a:match("^--icon%-size=(%d+)$");     if v then opts.icon_size = tonumber(v) end
    v = a:match("^--margin=(%d+)$");         if v then opts.margin = tonumber(v) end
    v = a:match("^--pad=(%d+)$");            if v then opts.pad = tonumber(v) end
    v = a:match("^--gap=(%d+)$");            if v then opts.gap = tonumber(v) end
    v = a:match("^--y=(%-?%d+)$");           if v then opts.y = tonumber(v) end
    v = a:match("^--timeout%-s=(%d+)$")
    if v then ffi.C.alarm(tonumber(v)) end
end

local conn = xcb.connect(nil)
opts.conn = conn
opts.on_change = function(n)
    log.info("lane-tray", "iconos visibles: %d", n)
end
opts.on_lost = function()
    log.info("lane-tray", "selección perdida: otro manager toma el relevo")
end

local host = host_mod.new(conn, opts)
log.info("lane-tray", "manager listo: wid=%s selección=_NET_SYSTEM_TRAY_S0",
    tostring(host.wid))

local atom_quit = xcb.intern_atom(conn, "_LANE_TRAY_QUIT", true)

while true do
    local ev = extra.wait_event(xcb, conn)
    if ev == nil then break end
    local t = bit.band(ev.response_type, 0x7f)
    if t == xcb.EVENT.ClientMessage then
        local cm = ffi.cast("xcb_client_message_event_t*", ev)
        if cm.type == atom_quit then
            log.info("lane-tray", "salida por _LANE_TRAY_QUIT")
            ffi.C.free(ev)
            break
        end
    end
    host:handle(ev)
    ffi.C.free(ev)
end

host:destroy()
xcb.disconnect(conn)
