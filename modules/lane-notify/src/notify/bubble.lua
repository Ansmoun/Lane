-- bubble.lua: burbujas de notificación flotantes sobre LaneTK.
-- Una ventana override-redirect por burbuja, apiladas desde la
-- esquina superior derecha. Cierre por click (dismiss) o timeout.
--
-- Construido SOBRE lo existente: patrón de ventana flotante de
-- widgets/popover.lua (LaneTK) + pango.draw_markup para el cuerpo.

local Window = require("lib.window")
local xcb    = require("lib.xcb")
local cairo  = require("lib.cairo")
local pango  = require("lib.pango")
local screens = require("lib.screens")
local log    = require("lib.log")

local M = {}

local WIDTH = 340
local RADIUS = 10
local PADDING = 12
local GAP = 8
local MARGIN = 12

-- Envuelve texto a ancho fijo con pango.measure (greedy).
local function wrap(text, max_w, font)
    if not text or text == "" then return {} end
    local out = {}
    local lines = {}
    for line in (text .. "\n"):gmatch("([^\n]*)\n") do
        lines[#lines + 1] = line
    end
    for _, line in ipairs(lines) do
        local rest = line
        while #rest > 0 do
            local wpx = pango.measure(rest, font)
            if wpx <= max_w then
                out[#out + 1] = rest
                rest = ""
            else
                -- corte por el último espacio que quepa
                local cut = nil
                for i = #rest, 1, -1 do
                    if rest:byte(i) == 32 then
                        if pango.measure(rest:sub(1, i - 1), font) <= max_w then
                            cut = i
                            break
                        end
                    end
                end
                if cut then
                    out[#out + 1] = rest:sub(1, cut - 1)
                    rest = rest:sub(cut + 1)
                else
                    -- corte duro por carácter
                    local lo, hi = 1, #rest
                    while lo < hi do
                        local mid = math.floor((lo + hi + 1) / 2)
                        if pango.measure(rest:sub(1, mid), font) <= max_w then lo = mid else hi = mid - 1 end
                    end
                    out[#out + 1] = rest:sub(1, lo)
                    rest = rest:sub(lo + 1)
                end
            end
        end
    end
    return out
end

local function rgb(T, name, fallback)
    local v = T and (T[name .. "_rgb"] or T[name]) or nil
    if type(v) == "table" then return v end
    return fallback
end

local Manager = {}
Manager.__index = Manager

-- Gestiona la pila de burbujas vivas.
function Manager.new(srv, opts)
    opts = opts or {}
    local self = setmetatable({
        srv = srv,
        theme = opts.theme,
        on_dismiss = opts.on_dismiss,
        on_action = opts.on_action,
        width = opts.width or WIDTH,
        gap = opts.gap or GAP,
        margin = opts.margin or MARGIN,
        max_visible = opts.max_visible,
        bubbles = {},   -- id -> {win=..., item=...}
    }, Manager)
    return self
end

function Manager:_theme()
    if not self.theme then
        local ok, t = pcall(require, "lib.theme")
        if ok and t.load then self.theme = t.load() end
    end
    return self.theme or {}
end

function Manager:show(item)
    self:hide(item.id)
    -- Límite de burbujas simultáneas: expulsa la más antigua (arriba).
    if self.max_visible and self:count() >= self.max_visible then
        local oldest
        for id, b in pairs(self.bubbles) do
            if not oldest or b.y < self.bubbles[oldest].y then oldest = id end
        end
        if oldest then self:hide(oldest) end
    end
    local T = self:_theme()
    local srv = self.srv

    local title_font = T.font or "Sans 11"
    local body_font = T.font_small or "Sans 9"

    local sw, sh = 1280, 800
    local list = screens.list()
    if list and list[1] then
        sw = list[1].w or 1280
        sh = list[1].h or 800
    end

    local body_lines = wrap(item.body, self.width - 2 * PADDING, body_font)
    local body_h = #body_lines * 16

    -- acciones: pares [clave, etiqueta]; "default" se invoca al hacer
    -- clic en el cuerpo (spec XDG), el resto son botones (máx. 3).
    local buttons, default_key = {}, nil
    for i = 1, #item.actions - 1, 2 do
        local key, label = item.actions[i], item.actions[i + 1]
        if key == "default" then
            default_key = key
        elseif #buttons < 3 then
            buttons[#buttons + 1] = { key = key, label = label or key }
        end
    end

    local BTN_H = 24
    local buttons_h = #buttons * BTN_H
    local h = PADDING + 20 + (item.body ~= "" and (4 + body_h) or 0)
        + (buttons_h > 0 and (buttons_h + PADDING) or 0) + PADDING

    -- posición: apiladas hacia abajo desde arriba-derecha
    local y = self.margin
    for _, b in pairs(self.bubbles) do
        local bh = b.h or 0
        if b.y + bh + self.gap > y then y = b.y + bh + self.gap end
    end
    local x = sw - self.width - self.margin

    local this = self
    local id = item.id

    local markup_body = (item.hints and item.hints["body-markup"] ~= nil)
        and (item.hints["body-markup"][2] ~= false)

    -- icono: ruta de archivo (app_icon absoluto) o nombre del tema de
    -- iconos; falla con gracia (sin icono no hay burbuja rota).
    local icon_surf = nil
    local ic = item.app_icon
    if ic and ic ~= "" then
        local ok_img, images = pcall(require, "lib.images")
        if ok_img and type(images.surface) == "function" then
            if ic:sub(1, 1) == "/" then
                icon_surf = images.surface(ic, 24, 24)
            else
                local ok_it, icon_theme = pcall(require, "lib.icon_theme")
                if ok_it and type(icon_theme.resolve) == "function" then
                    local p = icon_theme.resolve(ic, 24)
                    if p then icon_surf = images.surface(p, 24, 24) end
                end
            end
        end
    end

    local win = Window.new(srv, {
        kind = "menu",
        override_redirect = true,
        x = x, y = y, width = self.width, height = h,
        backing_store = 2,
        title = "lane-notify-bubble",
        on_draw = function(cr, cw, ch)
            local bg   = rgb(T, "bg_card", { 0.12, 0.12, 0.13 })
            local bord = rgb(T, "border", { 0.30, 0.30, 0.32 })
            local fg   = rgb(T, "fg", { 0.92, 0.92, 0.92 })
            local dim  = rgb(T, "fg_dim", { 0.65, 0.65, 0.65 })
            local acc  = rgb(T, "accent", { 0.35, 0.55, 0.95 })

            cairo.set_rgba(cr, bg[1], bg[2], bg[3], 0.97)
            cairo.rounded_rect(cr, 0, 0, cw, ch, RADIUS)
            cairo.fill(cr)
            cairo.set_rgb(cr, bord[1], bord[2], bord[3])
            cairo.set_line_width(cr, 1)
            cairo.rounded_rect(cr, 0.5, 0.5, cw - 1, ch - 1, RADIUS - 0.5)
            cairo.stroke(cr)

            -- barra lateral de acento
            cairo.set_rgb(cr, acc[1], acc[2], acc[3])
            cairo.rounded_rect(cr, 0, 0, 3, ch, 1.5)
            cairo.fill(cr)

            local tx = PADDING
            local ty = PADDING
            if icon_surf then
                cairo.set_source_surface(cr, icon_surf, PADDING, ty + 2)
                cairo.rectangle(cr, PADDING, ty + 2, 24, 24)
                cairo.fill(cr)
                tx = PADDING + 30
            end
            local app = item.app_name ~= "" and item.app_name or "Notificación"
            pango.draw_text(cr, tx, ty, string.upper(app), "Sans 7.5",
                { dim[1], dim[2], dim[3] })
            ty = ty + 20
            pango.draw_text(cr, tx, ty, item.summary, title_font,
                { fg[1], fg[2], fg[3] })
            ty = ty + 24
            if #body_lines > 0 then
                for _, line in ipairs(body_lines) do
                    if markup_body then
                        pango.draw_markup(cr, tx, ty, line, body_font,
                            { dim[1], dim[2], dim[3] })
                    else
                        pango.draw_text(cr, tx, ty, line, body_font,
                            { dim[1], dim[2], dim[3] })
                    end
                    ty = ty + 16
                end
            end
            if #buttons > 0 then
                local sy = ch - buttons_h - PADDING
                cairo.set_rgb(cr, bord[1], bord[2], bord[3])
                cairo.set_line_width(cr, 1)
                cairo.move_to(cr, PADDING, sy + 0.5)
                cairo.line_to(cr, cw - PADDING, sy + 0.5)
                cairo.stroke(cr)
                for i, b in ipairs(buttons) do
                    pango.draw_text(cr, tx, sy + (i - 1) * BTN_H + 5,
                        b.label, body_font,
                        { acc[1], acc[2], acc[3] })
                end
            end
        end,
        on_mouse = function(mx, my, button)
            if button ~= 1 then return end
            if #buttons > 0 then
                local buttons_top = h - buttons_h - PADDING
                if my >= buttons_top then
                    local idx = math.floor((my - buttons_top) / BTN_H) + 1
                    local b = buttons[idx]
                    if b then
                        this:hide(id)
                        if this.on_action then
                            pcall(this.on_action, id, b.key)
                        end
                        return
                    end
                end
            end
            this:hide(id)
            if default_key and this.on_action then
                pcall(this.on_action, id, default_key)
            elseif this.on_dismiss then
                pcall(this.on_dismiss, id)
            end
        end,
        on_key = function(key)
            if key.pressed and key.name == "Escape" then
                this:hide(id)
                if this.on_dismiss then pcall(this.on_dismiss, id) end
            end
        end,
    })

    self.bubbles[id] = { win = win, item = item, y = y, h = h }
    win:damage_all()
    win:draw()
    xcb.flush(srv.conn)
    log.info("lane-notify", "burbuja %d en (%d,%d) %dx%d", id, x, y, self.width, h)
    return win
end

function Manager:update(item)
    self:show(item)
end

function Manager:hide(id)
    local b = self.bubbles[id]
    if not b then return end
    self.bubbles[id] = nil
    if b.win and not b.win.destroyed then
        pcall(function()
            if type(b.win.destroy) == "function" then
                b.win:destroy()
            elseif b.win.shutdown then
                b.win:shutdown()
            else
                xcb.destroy_window(self.srv.conn, b.win.id)
            end
        end)
        pcall(function() xcb.flush(self.srv.conn) end)
    end
    -- re-apilar: re-mostrar las restantes compacta el stack
    local rest = {}
    for oid, ob in pairs(self.bubbles) do rest[#rest + 1] = ob.item end
    for _, it in ipairs(rest) do self:show(it) end
end

function Manager:count()
    local n = 0
    for _ in pairs(self.bubbles) do n = n + 1 end
    return n
end

M.Manager = Manager
M.wrap = wrap

return M
