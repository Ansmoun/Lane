-- host.lua: host de systray XEmbed (spec freedesktop system tray + XEmbed).
--
-- Adquiere la selección _NET_SYSTEM_TRAY_S<screen>, anuncia el manager
-- con un ClientMessage MANAGER al root, y embebe los iconos que piden
-- dock (opcode SYSTEM_TRAY_REQUEST_DOCK) en una tira override-redirect.
--
-- Los iconos son ventanas hijas REALES (reparent): el click les llega
-- nativamente, sin pasarlo por este proceso. El host solo gestiona
-- layout, ciclo de vida y los mensajes XEMBED.
--
-- Requiere una conexión xcb de lib.xcb (propia o compartida: el
-- constructor acepta conn externo para integrarse en lane-bar).

local ffi = require("ffi")
local bit = require("bit")
local xcb = require("lib.xcb")
local extra = require("src.tray.xcb_extra")

local M = {}

-- XEmbed (spec freedesktop/xembed-spec)
M.XEMBED_VERSION = 0
M.XEMBED_MAPPED  = 1
M.XEMBED_EMBEDDED_NOTIFY   = 0
M.XEMBED_WINDOW_ACTIVATE   = 1
M.XEMBED_WINDOW_DEACTIVATE = 2
M.XEMBED_REQUEST_FOCUS     = 3
M.XEMBED_FOCUS_IN  = 4
M.XEMBED_FOCUS_OUT = 5

-- freedesktop system tray spec
M.SYSTEM_TRAY_REQUEST_DOCK = 0

-- X11 ChangeSaveSet modes
M.SET_MODE_INSERT = 0
M.SET_MODE_DELETE = 1

-- Evento X11 ausente en la tabla EVENT de lib.xcb
M.EVENT_SELECTION_CLEAR = 29

function M.new(conn, opts)
    opts = opts or {}
    local self = setmetatable({
        conn = conn,
        screen = xcb.get_screen(conn, opts.screen or 0),
        icon_size = opts.icon_size or 22,
        pad = opts.pad or 4,
        gap = opts.gap or 4,
        margin = opts.margin or 4,
        y = opts.y or 0,
        background_pixel = opts.background_pixel or 0x272727,
        on_change = opts.on_change,
        on_lost = opts.on_lost,
        clients = {},   -- array de wid en orden de llegada
        by_wid = {},    -- wid -> índice en clients
    }, { __index = M })
    self:_setup()
    return self
end

function M:_atom(name)
    -- only_if_exists=false: el manager crea los átomos del spec si
    -- aún no existen (con true, _NET_SYSTEM_TRAY_S0 vuelve 0 y el
    -- dock request se pierde silenciosamente).
    return xcb.intern_atom(self.conn, name, false)
end

function M:_setup()
    local conn, screen = self.conn, self.screen
    self.atom_opcode  = self:_atom("_NET_SYSTEM_TRAY_OPCODE")
    self.atom_xembed  = self:_atom("_XEMBED")
    self.atom_xembed_info = self:_atom("_XEMBED_INFO")
    self.atom_manager = self:_atom("MANAGER")
    self.atom_selection = self:_atom(
        ("_NET_SYSTEM_TRAY_S%d"):format(0))

    -- Tira de iconos: override-redirect, esquina superior derecha.
    local event_mask = bit.bor(
        xcb.EVENT_MASK.SubstructureNotify,
        xcb.EVENT_MASK.Exposure)
    local wid, err = xcb.create_window(conn, {
        parent = screen.root,
        x = 0, y = self.y,
        width = self.icon_size + self.pad * 2,
        height = self.icon_size + self.pad * 2,
        background_pixel = self.background_pixel,
        override_redirect = true,
        event_mask = event_mask,
    })
    if not wid then error("lane-tray: no se crea la tira: " .. tostring(err)) end
    self.wid = wid
    xcb.map_window(conn, wid)

    -- Dueño de la selección de systray. CurrentTime (0) vale aquí:
    -- el servidor asigna el suyo y lo devuelve en el MANAGER.
    extra.set_selection_owner(conn, wid, self.atom_selection, 0)
    xcb.flush(conn)

    -- Anuncio: MANAGER al root (spec systray, sección Manager).
    xcb.send_client_message_root(conn, screen.root, {
        window = screen.root,
        type = self.atom_manager,
        format = 32,
        data = { 0, self.atom_selection, wid, 0, 0 },
    })
    xcb.flush(conn)
end

function M:_relayout()
    local conn = self.conn
    local n = #self.clients
    local w = self:_width_for(n)
    xcb.configure_window(conn, self.wid, bit.bor(
        xcb.CONFIG.X, xcb.CONFIG.Width), {
        x = w and (self.screen.width_in_pixels - w - self.margin) or -10000,
        width = w,
    })
    for i, cwid in ipairs(self.clients) do
        xcb.configure_window(conn, cwid, bit.bor(
            xcb.CONFIG.X, xcb.CONFIG.Y,
            xcb.CONFIG.Width, xcb.CONFIG.Height), {
            x = self.pad + (i - 1) * (self.icon_size + self.gap),
            y = self.pad,
            width = self.icon_size,
            height = self.icon_size,
        })
    end
    xcb.flush(conn)
    if self.on_change then self.on_change(n) end
end

function M:_width_for(n)
    if n <= 0 then return self.icon_size + self.pad * 2 end
    return self.pad * 2 + n * self.icon_size + (n - 1) * self.gap
end

-- Embebe una ventana cliente (flujo del spec systray).
function M:embed(client_wid)
    local conn = self.conn
    if self.by_wid[client_wid] then return end

    -- _XEMBED_INFO del cliente: [version, flags] (2 x CARD32).
    local mapped = true
    local info = xcb.get_property(conn, client_wid,
        self.atom_xembed_info, 0, 2)
    if info and info.format == 32 and info.data then
        mapped = bit.band(info.data[2] or 0, M.XEMBED_MAPPED) ~= 0
    end

    -- ChangeSaveSet antes del reparent: si el host muere, el icono
    -- vuelve a su padre original en vez de morir con él.
    extra.change_save_set(conn, M.SET_MODE_INSERT, client_wid)
    extra.reparent_window(conn, client_wid, self.wid,
        self.pad, self.pad)
    xcb.configure_window(conn, client_wid, bit.bor(
        xcb.CONFIG.X, xcb.CONFIG.Y,
        xcb.CONFIG.Width, xcb.CONFIG.Height), {
        x = self.pad, y = self.pad,
        width = self.icon_size, height = self.icon_size,
    })

    -- XEMBED_EMBEDDED_NOTIFY al cliente (mascara 0: lo recibe quien
    -- creó la ventana, que es el propio cliente).
    xcb.send_event(conn, client_wid, 0, {
        window = client_wid,
        type = self.atom_xembed,
        format = 32,
        data = { 0, M.XEMBED_EMBEDDED_NOTIFY, self.wid, 0, 0 },
    })

    if mapped then xcb.map_window(conn, client_wid) end
    xcb.flush(conn)

    self.clients[#self.clients + 1] = client_wid
    self.by_wid[client_wid] = #self.clients
    self:_relayout()
end

function M:remove(client_wid)
    local idx = self.by_wid[client_wid]
    if not idx then return end
    table.remove(self.clients, idx)
    self.by_wid[client_wid] = nil
    for w, i in pairs(self.by_wid) do
        if i > idx then self.by_wid[w] = i - 1 end
    end
    self:_relayout()
end

function M:count() return #self.clients end

-- Procesa un evento xcb del bucle del dueño de la conexión.
-- `ev` es el evento GENÉRICO de poll_event: se hace cast por tipo.
function M:handle(ev)
    local t = bit.band(ev.response_type, 0x7f)
    if t == xcb.EVENT.ClientMessage then
        local cm = ffi.cast("xcb_client_message_event_t*", ev)
        if cm.type == self.atom_opcode and cm.window == self.wid then
            local opcode = tonumber(cm.data[1])
            if opcode == M.SYSTEM_TRAY_REQUEST_DOCK then
                self:embed(tonumber(cm.data[2]))
            end
        elseif cm.type == self.atom_xembed then
            self:on_xembed(cm)
        end
    elseif t == xcb.EVENT.DestroyNotify then
        local dn = ffi.cast("xcb_destroy_notify_event_t*", ev)
        self:remove(tonumber(dn.window))
    elseif t == xcb.EVENT.ConfigureNotify then
        local cn = ffi.cast("xcb_configure_notify_event_t*", ev)
        if self.by_wid[tonumber(cn.window)] then
            xcb.configure_window(self.conn, cn.window, bit.bor(
                xcb.CONFIG.Width, xcb.CONFIG.Height), {
                width = self.icon_size, height = self.icon_size,
            })
            xcb.flush(self.conn)
        end
    elseif t == M.EVENT_SELECTION_CLEAR then
        -- Perdimos la selección: otro manager de systray tomó el relevo.
        if self.on_lost then self.on_lost() end
    end
end

function M:on_xembed(ev)
    local code = ev.data[1]
    if code == M.XEMBED_REQUEST_FOCUS then
        -- Sin teclado en el tray: ignorado por diseño.
    end
end

function M:destroy()
    local conn = self.conn
    for _, cwid in ipairs(self.clients) do
        extra.change_save_set(conn, M.SET_MODE_DELETE, cwid)
    end
    xcb.destroy_window(conn, self.wid)
    xcb.flush(conn)
end

return M
