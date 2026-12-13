-- canvas.lua: widget de lienzo del visor (Area subclass).
--
-- Dibuja la imagen actual con zoom/pan/rotación, maneja el drag de
-- pan y la rueda de zoom, y pide las imágenes al módulo unificado
-- lib.images (LRU con presupuesto). Precarga vecinas en un timer para
-- que navegar sea fluido.

local Area    = require("lib.area")
local cairo   = require("lib.cairo")
local pango   = require("lib.pango")
local images  = require("lib.images")
local state   = require("src.viewer.state")
local log     = require("lib.log")

-- cairo_rotate no está en bindings/cdef/cairo.lua (declaración propia,
-- guardada por si LaneTK la añade).
pcall(require("bindings.cdef.cairo").cdef,
    [[ void cairo_rotate(cairo_t *cr, double angle); ]])
local cairo_lib = require("ffi").load("libcairo.so.2")

local Canvas = setmetatable({}, { __index = Area })
Canvas.__index = Canvas

function Canvas.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Canvas)
    self.theme = opts.theme or {}
    self.st = opts.state        -- src.viewer.state
    self._surf = nil
    self._surf_key = nil
    self._drag = nil
    self.min_w, self.max_w = 200, 10000
    self.min_h, self.max_h = 150, 10000
    return self
end

-- Carga (con cache) la surface de la ruta actual al tamaño de
-- display (no a resolución completa: el presupuesto de RAM manda).
function Canvas:load_current()
    local path = self.st:current()
    if not path then self._surf = nil; self._surf_key = nil; return end
    local w = math.max(1, self:getWidth())
    local h = math.max(1, self:getHeight())
    local key = path .. "@" .. w .. "x" .. h
    -- Se pide SIEMPRE a images.surface: con hit es un touch del LRU
    -- (barato) y evita mostrar una surface ya destruida por una
    -- evicción; con miss decodifica. El LRU limita la memoria total.
    if key == self._surf_key and self._surf then
        local cached = images.surface(path, w * 2, h * 2)
        if cached == self._surf then return end
    end

    -- El decode va a display size x2 (margen para zoom moderado sin
    -- recargar).
    local surf, err = images.surface(path, w * 2, h * 2)
    if not surf then
        log.warn("imageview", "no carga %s: %s", path, tostring(err))
        self._surf = nil
        self._surf_key = key
        return
    end
    self._surf = surf
    self._surf_key = key
    self:damage()
end

function Canvas:draw(cr)
    local T = self.theme
    local bg = T.bg_rgb or { 0.08, 0.08, 0.08 }
    cairo.set_rgb(cr, bg[1], bg[2], bg[3])
    cairo.rectangle(cr, self.x0, self.y0, self:getWidth(), self:getHeight())
    cairo.fill(cr)

    self:load_current()
    local surf = self._surf
    local path = self.st:current()
    if not surf then
        local fg = T.fg_rgb or { 0.8, 0.8, 0.8 }
        cairo.set_rgb(cr, fg[1], fg[2], fg[3])
        pango.draw_text(cr, self.x0 + 12, self.y0 + 20,
            "sin imagen: " .. tostring(path or "(vacío)"))
        return
    end

    local ww, hh = self:getWidth(), self:getHeight()
    local iw = cairo.surface_width(surf)
    local ih = cairo.surface_height(surf)
    local x, y, dw, dh = state.draw_rect(iw, ih, ww, hh, self.st)

    cairo_lib.cairo_save(cr)
    cairo.translate(cr, x + dw / 2, y + dh / 2)
    cairo_lib.cairo_rotate(cr, math.rad(self.st.rotation))
    cairo.draw_surface(cr, surf, -dw / 2, -dh / 2, dw, dh)
    cairo_lib.cairo_restore(cr)
end

-- ── interacción ──────────────────────────────────────────────────

function Canvas:on_mouse_press(x, y, button)
    if button == 1 then
        self._drag = { x = x, y = y }
        return true
    end
end

function Canvas:on_mouse_release(x, y, button)
    if button == 1 then self._drag = nil end
end

function Canvas:on_mouse_move(x, y)
    if not self._drag then return end
    local dx = x - self._drag.x
    local dy = y - self._drag.y
    self._drag.x, self._drag.y = x, y
    self.st:pan(dx, dy)
    self:damage()
    return true
end

function Canvas:on_wheel(direction)
    if direction > 0 then self.st:zoom_in()
    else self.st:zoom_out() end
    self:damage()
    return true
end

-- Precarga la vecina siguiente en un timer (nav percibida fluida).
function Canvas:prefetch_neighbors(srv)
    if self._prefetch_timer then return end
    self._prefetch_timer = srv:add_timer(150, function()
        self._prefetch_timer = nil
        local n = self.st:count()
        if n < 2 then return end
        local w = math.max(1, self:getWidth()) * 2
        local h = math.max(1, self:getHeight()) * 2
        local nxt = self.st.paths[self.st.idx % n + 1]
        if nxt then images.surface(nxt, w, h) end
    end)
end

return Canvas
