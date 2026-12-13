-- service.lua: estado de notificaciones del daemon XDG.
-- Agnóstico de UI: el daemon registra callbacks y pinta con lo que
-- quiera (bubbles de LaneTK). Testeable sin X.
--
-- Spec: org.freedesktop.Notifications
--   Notify (susssasa{sv}i) -> u
--   CloseNotification (u)
--   GetCapabilities -> as
--   GetServerInformation -> ssss
--   señales: NotificationClosed (uu), ActionInvoked (us)
--
-- Motivos de cierre: 1 expirada, 2 cerrada por el usuario, 3 llamada
-- a CloseNotification, 4 indefinido.

local ffi = require("ffi")
-- struct timespec la define LaneTK en bindings/cdef/time.lua (sin guard:
-- redefinirla aborta TODO el cdef merge). Si ese módulo está en el path
-- lo cargamos nosotros primero; si no (headless), declaramos el nuestro.
pcall(require, "bindings.cdef.time")
if not pcall(ffi.typeof, "struct timespec") then
    ffi.cdef[[
        typedef long time_t;
        struct timespec {
            time_t tv_sec;
            long   tv_nsec;
        };
        int clock_gettime(int clk_id, struct timespec *tp);
    ]]
end
local ts = ffi.new("struct timespec")
local CLOCK_MONOTONIC = 1

-- Reloj monotónico de PARED en segundos. No usar os.clock(): es
-- tiempo de CPU y en un server en reposo (poll) no avanza (bug
-- vivido 2026-12-13: las notificaciones nunca expiraban).
local function monotonic_now()
    ffi.C.clock_gettime(CLOCK_MONOTONIC, ts)
    return tonumber(ts.tv_sec) + tonumber(ts.tv_nsec) / 1e9
end

local M = {}

local dbus_MSG_METHOD_CALL = 1

local REASON = { EXPIRED = 1, DISMISSED = 2, CLOSED = 3, UNDEFINED = 4 }
M.REASON = REASON

function M.new(opts)
    opts = opts or {}
    local self = setmetatable({
        default_timeout = opts.default_timeout or 5000,
        max_visible = opts.max_visible or 5,
        next_id = 1,
        items = {},   -- id -> notificacion
        order = {},   -- ids en orden de llegada (visibles)
        on_show = opts.on_show,     -- function(item)
        on_update = opts.on_update, -- function(item)
        on_close = opts.on_close,   -- function(item, reason)
    }, { __index = M })
    return self
end

function M.capabilities()
    return { "actions", "body", "body-markup", "icon-static" }
end

function M.server_information()
    return "lane-notify", "Lane", "0.1.0", "1.2"
end

-- Notify del spec. Devuelve el id asignado.
function M:notify(n)
    local id
    if n.replaces_id and n.replaces_id > 0 and self.items[n.replaces_id] then
        id = n.replaces_id
    else
        id = self.next_id
        self.next_id = id + 1
        self.order[#self.order + 1] = id
    end

    local timeout = n.expire_timeout
    if timeout == nil or timeout < 0 then timeout = self.default_timeout end

    local item = {
        id = id,
        app_name = n.app_name or "",
        app_icon = n.app_icon or "",
        summary = n.summary or "",
        body = n.body or "",
        actions = n.actions or {},
        hints = n.hints or {},
        timeout = timeout,
        added_at = monotonic_now(),
    }
    self.items[id] = item

    -- Presión: si hay demasiadas visibles, cierra la más vieja.
    while #self.order > self.max_visible do
        local oldest = table.remove(self.order, 1)
        if oldest ~= id then
            local old = self.items[oldest]
            self.items[oldest] = nil
            if old and self.on_close then
                pcall(self.on_close, old, REASON.EXPIRED)
            end
        else
            break
        end
    end

    if n.replaces_id and n.replaces_id > 0 and self.on_update then
        pcall(self.on_update, item)
    else
        pcall(self.on_show, item)
    end
    return id
end

-- Cierra una notificacion. Devuelve (item, reason) o nil.
function M:close(id, reason)
    local item = self.items[id]
    if not item then return nil end
    self.items[id] = nil
    for i, oid in ipairs(self.order) do
        if oid == id then table.remove(self.order, i); break end
    end
    if self.on_close then pcall(self.on_close, item, reason or REASON.CLOSED) end
    return item
end

-- Expiracion por reloj. now_s: os.clock() del llamador (mismo reloj
-- que added_at). Cierra las vencidas y devuelve las cerradas.
M.monotonic_now = monotonic_now

function M:tick(now_s)
    now_s = now_s or monotonic_now()
    local closed = {}
    for i = #self.order, 1, -1 do
        local id = self.order[i]
        local item = self.items[id]
        if item and item.timeout > 0 then
            if (now_s - item.added_at) * 1000 >= item.timeout then
                self:close(id, REASON.EXPIRED)
                closed[#closed + 1] = id
            end
        end
    end
    return closed
end

function M:count() return #self.order end

function M:get(id) return self.items[id] end

M.spec_handlers = {}

-- Conecta el servicio a una conexion dbus: registra el handler de
-- org.freedesktop.Notifications y responde a los 4 metodos del spec.
-- on_action: function(id, action_key) para ActionInvoked.
function M.attach(self, conn, on_action)
    conn:on("org.freedesktop.Notifications", function(msg)
        if msg.type ~= dbus_MSG_METHOD_CALL then
            -- señales ajenas: ignorar
            return
        end
        local m = msg.member
        if m == "Notify" then
            local id = self:notify({
                app_name = msg.body[1],
                replaces_id = msg.body[2],
                app_icon = msg.body[3],
                summary = msg.body[4],
                body = msg.body[5],
                actions = msg.body[6],
                hints = msg.body[7],
                expire_timeout = msg.body[8],
            })
            conn:reply(msg, "u", { id })
        elseif m == "CloseNotification" then
            self:close(msg.body[1], REASON.CLOSED)
            conn:reply(msg, "", {})
        elseif m == "GetCapabilities" then
            conn:reply(msg, "as", { M.capabilities() })
        elseif m == "GetServerInformation" then
            local name, vendor, version, spec_version = M.server_information()
            conn:reply(msg, "ssss", { name, vendor, version, spec_version })
        elseif m == "InvokeAction" then
            -- extension interna de pruebas (no forma parte del spec)
            if on_action then pcall(on_action, msg.body[1], msg.body[2]) end
            conn:reply(msg, "", {})
        else
            conn:reply_error(msg, "org.freedesktop.DBus.Error.UnknownMethod",
                "metodo desconocido: " .. tostring(m))
        end
    end)
end

-- Emite las señales del spec.
function M.emit_closed(conn, id, reason)
    conn:emit_signal("/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "NotificationClosed",
        "uu", { id, reason })
end

function M.emit_action(conn, id, action_key)
    conn:emit_signal("/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "ActionInvoked",
        "us", { id, action_key })
end

return M
