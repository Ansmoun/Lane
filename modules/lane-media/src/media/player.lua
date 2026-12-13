-- player.lua: transporte sobre un backend (clase compartida B4).
--
-- Una sola clase para música y video: playlist + estado de
-- reproducción + callbacks. El backend (null, libmpv, ...) se inyecta;
-- lane-media no conoce libmpv. Los frontales (lane-video, música)
-- construyen su UI con transport_ui y consumen ESTA clase.

local Playlist = require("src.media.playlist")
local Backend  = require("src.media.backend")
local log      = require("lib.log")

local M = {}
M.__index = M

-- opts:
--   backend        nombre registrado ("null", ...) u objeto backend
--   backend_opts   tabla para la factory del backend
--   kind           "audio" | "video" (solo informativo/logs)
--   on_state(state)           cambio playing/paused/stopped
--   on_track(track | nil)     pista actual cambió
--   on_tick(pos, dur)         posición (lo llama poll())
function M.new(opts)
    opts = opts or {}
    local self = setmetatable({
        kind = opts.kind or "audio",
        playlist = opts.playlist or Playlist.new(),
        on_state = opts.on_state,
        on_track = opts.on_track,
        on_tick  = opts.on_tick,
        state = "stopped",
        _backend = nil,
        _poll_timer = nil,
        _srv = opts.srv,
    }, M)

    if type(opts.backend) == "table" then
        self._backend = opts.backend
    else
        local b, err = Backend.new(opts.backend or "null", opts.backend_opts)
        if not b then
            log.warn("media", "backend %s: %s; uso null", tostring(opts.backend), tostring(err))
            b = assert(Backend.new("null", opts.backend_opts))
        end
        self._backend = b
    end
    return self
end

function M:backend() return self._backend end

local function set_state(self, s)
    if s ~= self.state then
        self.state = s
        if self.on_state then self.on_state(s) end
    end
end

function M:load(path)
    local ok = self._backend.load(path)
    if not ok then return false end
    self.playlist:select_path(path)
    set_state(self, "paused")
    if self.on_track then self.on_track(self.playlist:current()) end
    return true
end

function M:play()
    local ok = self._backend.play()
    if ok then set_state(self, "playing") end
    return ok
end

function M:pause()
    local ok = self._backend.pause()
    if ok then set_state(self, "paused") end
    return ok
end

function M:toggle()
    local ok = self._backend.toggle()
    if ok then
        set_state(self, self._backend.state() or self.state)
    end
    return ok
end

function M:stop()
    local ok = self._backend.stop()
    if ok then set_state(self, "stopped") end
    return ok
end

-- Pista siguiente/anterior (wrap); carga y reproduce.
function M:next()
    local t = self.playlist:next()
    if not t then return nil end
    self:load(t.path)
    self:play()
    return t
end

function M:prev()
    local t = self.playlist:prev()
    if not t then return nil end
    self:load(t.path)
    self:play()
    return t
end

-- Reproduce la pista actual (o la primera si no hay índice).
function M:play_current()
    local t = self.playlist:current()
    if not t and #self.playlist.tracks > 0 then
        t = self.playlist:set_index(1)
    end
    if not t then return false end
    self:load(t.path)
    self:play()
    return true
end

function M:seek(delta)
    return self._backend.seek(delta)
end

function M:set_pos(seconds)
    return self._backend.set_pos(seconds)
end

function M:set_volume(v)
    return self._backend.set_volume(v)
end

-- Consulta de posición; dispara on_tick. Llamarla desde un timer del
-- frontal (poll_ms) o a mano. Devuelve pos, dur.
function M:poll()
    local pos = self._backend.position()
    local dur = self._backend.duration()
    if self.on_tick and pos then self.on_tick(pos, dur) end
    return pos, dur
end

-- Timer de posición con el server de LaneTK (opcional; los frontales
-- pueden hacerlo ellos mismos si ya tienen timers).
function M:start_polling(ms)
    if not self._srv or not self._srv.add_timer then return false end
    self:stop_polling()
    self._poll_timer = self._srv:add_timer(ms or 500, function()
        return self:poll()
    end)
    return true
end

function M:stop_polling()
    if self._poll_timer then
        if self._poll_timer.cancel then self._poll_timer:cancel() end
        self._poll_timer = nil
    end
end

function M:shutdown()
    self:stop_polling()
    if self._backend and self._backend.shutdown then
        self._backend.shutdown()
    end
end

return M
