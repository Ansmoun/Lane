-- backend.lua: interfaz de backends de reproducción + registro.
--
-- Un backend es una fábrica que devuelve un objeto con ESTA interfaz
-- (todo puede fallar con nil, err; el player lo tolera):
--
--   load(path)            -> ok(bool), err
--   play()                -> ok(bool)
--   pause()               -> ok(bool)
--   toggle()              -> ok(bool)
--   stop()                -> ok(bool)
--   seek(delta_s)         -> ok(bool)
--   set_pos(seconds)      -> ok(bool)
--   position()            -> seconds | nil
--   duration()            -> seconds | nil
--   state()               -> "playing" | "paused" | "stopped"
--   set_volume(0..1)      -> ok(bool)
--   shutdown()            -> nil (al destruir el player)
--
-- Backends incluidos: "null" (no reproduce nada; para specs y demo).
-- El backend real de video (libmpv) y el de música se registran con
-- M.register() desde sus módulos, sin acoplar lane-media a nadie.

local log = require("lib.log")

local M = {}

local _factories = {}

function M.register(name, factory)
    if type(factory) ~= "function" then
        log.warn("media", "backend %s: factory no es funcion", tostring(name))
        return false
    end
    _factories[name] = factory
    return true
end

function M.available()
    local out = {}
    for k in pairs(_factories) do out[#out + 1] = k end
    table.sort(out)
    return out
end

function M.new(name, opts)
    local f = _factories[name]
    if not f then
        return nil, ("backend '%s' no registrado (hay: %s)")
            :format(tostring(name), table.concat(M.available(), ", "))
    end
    local ok, obj = pcall(f, opts or {})
    if not ok or type(obj) ~= "table" then
        return nil, ("backend '%s' fallo al crearse: %s")
            :format(tostring(name), tostring(obj))
    end
    return obj
end

-- ── Backend null ─────────────────────────────────────────────────
-- No toca hardware ni procesos. Simula avance de posición con el
-- reloj: sirve para specs deterministas (con clock inyectable) y
-- para el demo del transporte sin medios reales.

M.register("null", function(opts)
    opts = opts or {}
    local clock = opts.clock or os.time
    local st = {
        path = nil,
        playing = false,
        stopped = true,
        pos0 = 0,          -- posición al último play/seek
        t0 = 0,            -- clock() en ese momento
        dur = opts.fake_duration or 180,
    }
    local b = {}

    function b.load(path)
        st.path = path
        st.playing = false
        st.stopped = false
        st.pos0 = 0
        st.t0 = clock()
        return true
    end
    function b.play()
        if not st.path then return false end
        if not st.playing then st.playing = true; st.stopped = false; st.t0 = clock() end
        return true
    end
    function b.pause()
        if st.playing then
            st.pos0 = st.pos0 + (clock() - st.t0)
            st.playing = false
        end
        return true
    end
    function b.toggle()
        if st.playing then b.pause() else b.play() end
        return true
    end
    function b.stop()
        st.playing = false
        st.stopped = true
        st.pos0 = 0
        return true
    end
    local function now_pos()
        local p = st.pos0
        if st.playing then p = p + (clock() - st.t0) end
        if p < 0 then p = 0 end
        if p > st.dur then p = st.dur end
        return p
    end
    function b.seek(d)
        local p = now_pos() + (d or 0)
        if p < 0 then p = 0 end
        if p > st.dur then p = st.dur end
        st.pos0 = p
        st.t0 = clock()
        return true
    end
    function b.set_pos(s)
        st.pos0 = math.max(0, math.min(st.dur, s or 0))
        st.t0 = clock()
        return true
    end
    function b.position() return now_pos() end
    function b.duration() return st.dur end
    function b.state()
        if not st.path or st.stopped then return "stopped" end
        return st.playing and "playing" or "paused"
    end
    function b.set_volume(v) st.vol = v; return true end
    function b.shutdown() return nil end
    return b
end)

return M
