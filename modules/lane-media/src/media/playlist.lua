-- playlist.lua: modelo de lista de reproducción (puro, sin UI).
--
-- Índices 1-based. Navegación con wrap. Orden alfabético opcional al
-- añadir en lote (add_dir). Cada pista: { path = "...", title = "..." }.

local M = {}
M.__index = M

function M.new(opts)
    opts = opts or {}
    return setmetatable({
        tracks = {},
        idx = 0,          -- 0 = sin pista actual
        on_change = opts.on_change,
    }, M)
end

function M:count() return #self.tracks end

function M:current()
    if self.idx >= 1 and self.idx <= #self.tracks then
        return self.tracks[self.idx]
    end
    return nil
end

local function title_of(path)
    return (path:match("([^/]+)$") or path):gsub("%.%w+$", "")
end

function M:add(path, meta)
    if type(path) ~= "string" or path == "" then return false end
    local t = { path = path, title = (meta and meta.title) or title_of(path) }
    if meta then
        if meta.duration then t.duration = meta.duration end
        if meta.artist then t.artist = meta.artist end
    end
    self.tracks[#self.tracks + 1] = t
    return true
end

-- Añade en lote filtrando por extensión (audio o video según kind)
-- y orden alfabético por nombre de archivo.
function M:add_dir(paths, kind, is_kind)
    local out = {}
    for _, p in ipairs(paths or {}) do
        if is_kind(p) then out[#out + 1] = p end
    end
    table.sort(out, function(a, b)
        local an, bn = a:match("([^/]+)$") or a, b:match("([^/]+)$") or b
        return an:lower() < bn:lower()
    end)
    for _, p in ipairs(out) do self:add(p) end
    return #out
end

function M:remove(i)
    if i < 1 or i > #self.tracks then return false end
    table.remove(self.tracks, i)
    if #self.tracks == 0 then
        self.idx = 0
    elseif self.idx > i then
        self.idx = self.idx - 1
    elseif self.idx > #self.tracks then
        self.idx = #self.tracks
    end
    if self.on_change then self.on_change(self) end
    return true
end

function M:clear()
    self.tracks = {}
    self.idx = 0
    if self.on_change then self.on_change(self) end
end

function M:set_index(i)
    local n = #self.tracks
    if n == 0 then self.idx = 0; return nil end
    if i < 1 then i = n elseif i > n then i = 1 end
    local changed = (i ~= self.idx)
    self.idx = i
    if changed and self.on_change then self.on_change(self) end
    return self.tracks[i]
end

function M:next()  return self:set_index(self.idx + 1) end
function M:prev()  return self:set_index(self.idx - 1) end

-- Marca la pista actual por ruta (si está); devuelve su índice o nil.
function M:select_path(path)
    for i, t in ipairs(self.tracks) do
        if t.path == path then return self:set_index(i) end
    end
    return nil
end

return M
