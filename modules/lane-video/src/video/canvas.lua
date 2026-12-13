-- canvas.lua: lienzo del reproductor de video (Area subclass).
--
-- Placeholder de video (B3): letterbox 16:9 con borde acento, título
-- centrado y línea de OSD "<glifo> pos / dur" con tokens del tema.
-- El backend real (libmpv, issue coord- #9) dibujará aquí cuando el
-- COORD lo apruebe; la interfaz del canvas no cambia.

local Area  = require("lib.area")
local cairo = require("lib.cairo")
local pango = require("lib.pango")
local frame = require("src.video.frame")

local Canvas = setmetatable({}, { __index = Area })
Canvas.__index = Canvas

function Canvas.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Canvas)
    self.theme = opts.theme or {}
    self.player = opts.player
    self.min_w, self.max_w = 200, 10000
    self.min_h, self.max_h = 120, 10000
    return self
end

function Canvas:draw(cr)
    local T = self.theme
    local ww, hh = self:getWidth(), self:getHeight()
    local bg = T.bg_rgb or { 0.08, 0.08, 0.08 }
    cairo.set_rgb(cr, bg[1], bg[2], bg[3])
    cairo.rectangle(cr, self.x0, self.y0, ww, hh)
    cairo.fill(cr)

    local p = self.player
    local track = p and p.playlist and p.playlist:current()
    local state = p and p.state or "stopped"
    local pos = p and p._backend and p._backend.position() or nil
    local dur = p and p._backend and p._backend.duration() or nil

    local accent = T.accent_rgb or { 0.85, 0.65, 0.2 }
    local fg = T.fg_rgb or { 0.85, 0.85, 0.85 }

    if track then
        local x, y, w, h = frame.fit(16, 9, ww - 24, hh - 24)
        x, y = x + self.x0 + 12, y + self.y0 + 12
        local inner = T.surface_rgb or { 0.13, 0.13, 0.13 }
        cairo.set_rgb(cr, inner[1], inner[2], inner[3])
        cairo.rectangle(cr, x, y, w, h)
        cairo.fill(cr)
        cairo.set_rgb(cr, accent[1], accent[2], accent[3])
        cairo.set_line_width(cr, 2)
        cairo.rectangle(cr, x, y, w, h)
        cairo.stroke(cr)

        cairo.set_rgb(cr, fg[1], fg[2], fg[3])
        pango.draw_text(cr, x + 12, y + 12, track.title or "")
        pango.draw_text(cr, x + 12, y + h - 34, frame.progress_bar(pos, dur, 24))
    else
        cairo.set_rgb(cr, fg[1] * 0.6, fg[2] * 0.6, fg[3] * 0.6)
        pango.draw_text(cr, self.x0 + ww / 2 - 40, self.y0 + hh / 2 - 10,
            "sin video: elige uno de la lista")
    end

    cairo.set_rgb(cr, accent[1], accent[2], accent[3])
    pango.draw_text(cr, self.x0 + 12, self.y0 + hh - 26,
        frame.osd_line(state, pos, dur))
end

return Canvas
