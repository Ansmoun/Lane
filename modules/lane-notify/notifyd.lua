-- notifyd.lua: daemon de notificaciones XDG de Lane.
--
--   ./run notifyd.lua            -- modo escritorio: burbujas LaneTK
--   ./run notifyd.lua --headless --duration-ms 8000
--                                -- modo prueba: sin X, atiende el
--                                -- bus y escribe eventos en stdout
--
-- Sirve org.freedesktop.Notifications en el bus de sesión
-- (DBUS_SESSION_BUS_ADDRESS). El evento Notify y los cierres se
-- registran en stdout como NOTIFY/CLOSED para la evidencia.

local dbus    = require("src.notify.dbus")
local service = require("src.notify.service")

local headless = false
local duration_ms = nil
for _, a in ipairs(arg or {}) do
    if a == "--headless" then headless = true end
    local d = a:match("^--duration%-ms=(%d+)$")
    if d then duration_ms = tonumber(d) end
end

local function log_event(line)
    io.stdout:write(line .. "\n")
    io.stdout:flush()
end

local conn, err = dbus.connect()
if not conn then
    io.stderr:write("notifyd: no conecta al bus: " .. tostring(err) .. "\n")
    os.exit(1)
end

local ok = conn:request_name("org.freedesktop.Notifications", 4)
if not ok then
    io.stderr:write("notifyd: org.freedesktop.Notifications ya atendido\n")
    os.exit(1)
end
log_event("READY " .. tostring(conn.unique_name))

local events = { notify = 0, closed = 0, action = 0 }

if headless then
    svc = service.new({
        on_show = function(item)
            events.notify = events.notify + 1
            log_event(("NOTIFY id=%d app=%s summary=%s body=%s actions=%d")
                :format(item.id, item.app_name, item.summary,
                        item.body, #item.actions / 2))
        end,
        on_close = function(item, reason)
            events.closed = events.closed + 1
            log_event(("CLOSED id=%d reason=%d"):format(item.id, reason))
        end,
    })
    service.attach(svc, conn, function(id, key)
        events.action = events.action + 1
        log_event(("ACTION id=%d key=%s"):format(id, tostring(key)))
    end)

    local deadline = duration_ms and (service.monotonic_now() + duration_ms / 1000)
        or (service.monotonic_now() + 30)
    while service.monotonic_now() < deadline do
        conn:dispatch()
        svc:tick(service.monotonic_now())
    end
    conn:close()
    log_event(("SUMMARY notify=%d closed=%d action=%d")
        :format(events.notify, events.closed, events.action))
    os.exit(0)
end

-- ── modo escritorio: burbujas con LaneTK ────────────────────────
local Server = require("lib.server")
local theme  = require("lib.theme")
local log    = require("lib.log")
local bubble = require("src.notify.bubble")

local srv = Server.new({ exit_on_empty = false })
local T = theme.load()

-- Claves propias con fallbacks (para-ALFA: formalizarlas en el schema
-- de lib.config, canal [A02]/[B07]).
local ncfg = { default_timeout = 5000, width = 340, margin = 12,
               gap = 8, max_visible = 4 }
local ok_cfg, config = pcall(require, "lib.config")
if ok_cfg then
    local ok_g, cfg = pcall(config.get)
    if ok_g and type(cfg) == "table" and type(cfg.session) == "table"
        and type(cfg.session.notifications) == "table" then
        local n = cfg.session.notifications
        if type(n.default_timeout) == "number" then
            ncfg.default_timeout = n.default_timeout end
        if type(n.width) == "number" then ncfg.width = n.width end
        if type(n.margin) == "number" then ncfg.margin = n.margin end
        if type(n.gap) == "number" then ncfg.gap = n.gap end
        if type(n.max_visible) == "number" then
            ncfg.max_visible = n.max_visible end
    end
end

local svc  -- forward: on_action del manager lo cierra
local manager = bubble.Manager.new(srv, {
    theme = T,
    width = ncfg.width,
    margin = ncfg.margin,
    gap = ncfg.gap,
    max_visible = ncfg.max_visible,
    on_dismiss = function(id) end,   -- service:close lo emite el daemon
    on_action = function(id, key)
        events.action = events.action + 1
        log_event(("ACTION id=%d key=%s"):format(id, tostring(key)))
        service.emit_action(conn, id, key)
        if svc:get(id) then svc:close(id, service.REASON.DISMISSED) end
    end,
})

local svc = service.new({
    default_timeout = ncfg.default_timeout,
    on_show = function(item)
        events.notify = events.notify + 1
        log_event(("NOTIFY id=%d app=%s summary=%s"):format(
            item.id, item.app_name, item.summary))
        manager:show(item)
    end,
    on_update = function(item)
        manager:update(item)
    end,
    on_close = function(item, reason)
        events.closed = events.closed + 1
        log_event(("CLOSED id=%d reason=%d"):format(item.id, reason))
        manager:hide(item.id)
        service.emit_closed(conn, item.id, reason)
    end,
})
service.attach(svc, conn, function(id, key)
    events.action = events.action + 1
    log_event(("ACTION id=%d key=%s"):format(id, tostring(key)))
    service.emit_action(conn, id, key)
end)

-- El socket del bus entra al loop del server (poll de server.lua).
srv:add_fd(conn.fd, function()
    conn:dispatch()
end)

-- Expiración: un timer de 250 ms es más que suficiente (spec XDG).
srv:add_timer(250, function()
    svc:tick(service.monotonic_now())
end)

log.info("lane-notify", "daemon listo (%s)", tostring(conn.unique_name))
srv:run()
conn:close()
