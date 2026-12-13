-- state.lua: estado puro del visor (sin cairo ni X). Testeable.
--
-- índice con wrap-around, zoom con clamps, rotación en pasos de 90°
-- y pan libre. El fit lo calcula el canvas (depende del tamaño de la
-- ventana), pero la función es pura y vive aquí.

local M = {}
M.__index = M

M.ZOOM_MIN = 0.1
M.ZOOM_MAX = 8.0

function M.new(paths, opts)
    opts = opts or {}
    local self = setmetatable({
        paths = paths or {},
        idx = 1,
        zoom = nil,      -- nil = auto-fit
        rotation = 0,    -- grados, múltiplos de 90
        pan_x = 0,
        pan_y = 0,
        on_change = opts.on_change,
    }, M)
    if opts.start and opts.start >= 1 and opts.start <= #self.paths then
        self.idx = opts.start
    end
    return self
end

function M:count() return #self.paths end
function M:current() return self.paths[self.idx] end

function M:_emit()
    if self.on_change then self.on_change(self.idx) end
end

function M:set_index(i)
    if #self.paths == 0 then return end
    if i < 1 then i = #self.paths end
    if i > #self.paths then i = 1 end
    if i == self.idx then return end
    self.idx = i
    -- nueva imagen: pan a cero; zoom y rotación se conservan.
    self.pan_x, self.pan_y = 0, 0
    self:_emit()
end

function M:next() self:set_index(self.idx + 1) end
function M:prev() self:set_index(self.idx - 1) end

function M:zoom_in(factor)
    factor = factor or 1.25
    local z = (self.zoom or 1.0) * factor
    if z < M.ZOOM_MIN then z = M.ZOOM_MIN end
    if z > M.ZOOM_MAX then z = M.ZOOM_MAX end
    self.zoom = z
end

function M:zoom_out() self:zoom_in(1 / 1.25) end

function M:zoom_fit() self.zoom = nil end

function M:zoom_abs(z)
    if z < M.ZOOM_MIN then z = M.ZOOM_MIN end
    if z > M.ZOOM_MAX then z = M.ZOOM_MAX end
    self.zoom = z
end

function M:rotate()
    self.rotation = (self.rotation + 90) % 360
end

function M:pan(dx, dy)
    self.pan_x = self.pan_x + dx
    self.pan_y = self.pan_y + dy
end

-- Zoom que encaja la imagen (con su rotación) en el viewport.
-- Pura: la usan el canvas y los specs.
function M.fit_zoom(iw, ih, ww, hh, rotation)
    if not iw or iw <= 0 or not ih or ih <= 0 then return 1.0 end
    if rotation and rotation % 180 == 90 then
        iw, ih = ih, iw
    end
    return math.min(ww / iw, hh / ih)
end

-- Rect final dibujado (para specs y hit-testing): centro del viewport,
-- pan y zoom aplicados. Devuelve x, y (esquina sup-izq), w, h.
function M.draw_rect(iw, ih, ww, hh, st)
    local z = st.zoom or M.fit_zoom(iw, ih, ww, hh, st.rotation)
    local rot = st.rotation % 180 == 90
    local dw = (rot and ih or iw) * z
    local dh = (rot and iw or ih) * z
    local x = (ww - dw) / 2 + st.pan_x
    local y = (hh - dh) / 2 + st.pan_y
    return x, y, dw, dh
end

return M
