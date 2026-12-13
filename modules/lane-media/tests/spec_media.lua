-- spec_media.lua: specs de lane-media (puro, sin X ni backends reales).
-- Uso: ./run tests/spec_media.lua
local Playlist = require("src.media.playlist")
local Backend  = require("src.media.backend")
local Player   = require("src.media.player")
local fmt      = require("src.media.format")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

-- ── format ──────────────────────────────────────────────────────
spec("fmt_time: MM:SS y H:MM:SS", function()
    eq(fmt.fmt_time(0), "00:00")
    eq(fmt.fmt_time(83), "01:23")
    eq(fmt.fmt_time(3599), "59:59")
    eq(fmt.fmt_time(3600), "1:00:00")
    eq(fmt.fmt_time(3723), "1:02:03")
    eq(fmt.fmt_time(nil), "--:--")
    eq(fmt.fmt_time(-5), "--:--")
    eq(fmt.fmt_time(0/0), "--:--")
end)

spec("osd_time: con y sin duración", function()
    eq(fmt.osd_time(83, 296), "01:23 / 04:56")
    eq(fmt.osd_time(83, nil), "01:23")
    eq(fmt.osd_time(10, 0), "00:10")
end)

spec("is_audio / is_video", function()
    eq(fmt.is_audio("x/cancion.MP3"), true)
    eq(fmt.is_audio("x/foto.png"), false)
    eq(fmt.is_video("x/peli.mkv"), true)
    eq(fmt.is_video("x/peli.mp3"), false)
end)

-- ── playlist ────────────────────────────────────────────────────
spec("playlist: add, título derivado, current", function()
    local pl = Playlist.new()
    pl:add("/m/A.mp3"); pl:add("/m/B.flac", { title = "Bespoke" })
    eq(pl:count(), 2)
    eq(pl:current(), nil)  -- idx 0
    pl:set_index(1)
    eq(pl:current().title, "A")
    pl:set_index(2)
    eq(pl:current().title, "Bespoke")
end)

spec("playlist: next/prev con wrap", function()
    local pl = Playlist.new()
    pl:add("a"); pl:add("b"); pl:add("c")
    pl:set_index(3)
    local t = pl:next()
    eq(t.path, "a")            -- wrap
    pl:set_index(1)
    eq(pl:prev().path, "c")    -- wrap hacia atrás
end)

spec("playlist: remove ajusta idx", function()
    local pl = Playlist.new()
    pl:add("a"); pl:add("b"); pl:add("c")
    pl:set_index(3)
    pl:remove(1)               -- [b, c], idx 3 -> 2
    eq(pl:count(), 2)
    eq(pl.idx, 2)
    eq(pl:current().path, "c")
    pl:clear()
    eq(pl:count(), 0); eq(pl.idx, 0); eq(pl:current(), nil)
end)

spec("playlist: add_dir filtra y ordena alfabético", function()
    local pl = Playlist.new()
    local added = pl:add_dir(
        { "/d/zebra.mp3", "/d/Apple.flac", "/d/nota.txt", "/d/mango.OGG" },
        "audio", fmt.is_audio)
    eq(added, 3)
    eq(pl.tracks[1].path, "/d/Apple.flac")
    eq(pl.tracks[3].path, "/d/zebra.mp3")
end)

spec("playlist: set_index fuera de rango hace wrap", function()
    local pl = Playlist.new()
    pl:add("a"); pl:add("b")
    eq(pl:set_index(99).path, "a")
    eq(pl:set_index(-3).path, "b")
    local empty = Playlist.new()
    eq(empty:set_index(1), nil); eq(empty.idx, 0)
end)

spec("playlist: on_change en set_index con cambio real", function()
    local fired = 0
    local pl = Playlist.new({ on_change = function() fired = fired + 1 end })
    pl:add("a"); pl:add("b")
    pl:set_index(2)
    pl:set_index(2)  -- mismo idx: no dispara
    eq(fired, 1)
end)

-- ── backend ─────────────────────────────────────────────────────
spec("backend: null registrado; desconocido da nil, err", function()
    local b = Backend.new("null", { fake_duration = 100 })
    eq(b ~= nil, true)
    local x, err = Backend.new("mpv-inexistente")
    eq(x, nil)
    eq(type(err), "string")
end)

spec("backend null: estados y posición simulada", function()
    local t = 0
    local b = Backend.new("null", { fake_duration = 100, clock = function() return t end })
    eq(b.state(), "stopped")
    b.load("/x/a.mp3")
    eq(b.state(), "paused")
    b.play()
    eq(b.state(), "playing")
    t = t + 10
    eq(math.floor(b.position()), 10)
    b.pause()
    t = t + 50
    eq(math.floor(b.position()), 10)   -- en pausa no avanza
    b.seek(5)
    eq(math.floor(b.position()), 15)
    b.set_pos(90)
    b.play()
    t = t + 100
    eq(b.position(), 100)              -- clamp a dur
    b.stop()
    eq(b.state(), "stopped")
    eq(b.position(), 0)
end)

spec("backend: registro custom", function()
    Backend.register("fake-test", function(opts)
        return { load = function() return true end, state = function() return "playing" end }
    end)
    local b = Backend.new("fake-test")
    eq(b.state(), "playing")
end)

-- ── player ──────────────────────────────────────────────────────
spec("player: carga, play/pausa, callbacks", function()
    local states, tracks = {}, {}
    local pl = Playlist.new()
    pl:add("/a.mp3"); pl:add("/b.mp3")
    local p = Player.new({
        backend = "null", backend_opts = { fake_duration = 60 },
        playlist = pl,
        on_state = function(s) states[#states + 1] = s end,
        on_track = function(t) tracks[#tracks + 1] = t.path end,
    })
    eq(p.state, "stopped")
    p:play_current()
    eq(p.state, "playing")
    eq(pl.idx, 1)
    eq(tracks[1], "/a.mp3")
    p:toggle()
    eq(p.state, "paused")
    p:next()
    eq(p.state, "playing")
    eq(pl.idx, 2)
    eq(tracks[2], "/b.mp3")
    p:stop()
    eq(p.state, "stopped")
    eq(#states >= 4, true)
end)

spec("player: poll da posición y duración", function()
    local ticks = {}
    local p = Player.new({
        backend = "null", backend_opts = { fake_duration = 30 },
        on_tick = function(pos, dur) ticks[#ticks + 1] = { pos, dur } end,
    })
    p:load("/a.mp3")
    p:play()
    local pos, dur = p:poll()
    eq(dur, 30)
    eq(pos >= 0 and pos <= 30, true)
    eq(#ticks, 1)
end)

spec("player: backend inyectado como objeto", function()
    local p = Player.new({ backend = Backend.new("null") })
    eq(p:load("/x.flac"), true)
    eq(p.state, "paused")
end)

spec("player: shutdown no explota", function()
    local p = Player.new({ backend = "null" })
    p:shutdown()
    p:shutdown()
    eq(true, true)
end)

print(("spec_media: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
