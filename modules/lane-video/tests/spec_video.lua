-- tests/spec_video.lua — specs de lane-video (B3).
-- Puro: geometría del frame, OSD, escaneo de biblioteca y playlist.
-- Sin X ni backend. Uso: ./run tests/spec_video.lua

local frame   = require("src.video.frame")
local library = require("src.video.library")
local fmt     = require("src.media.format")
local Playlist = require("src.media.playlist")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

-- frame.fit: 16:9 en 640x400 → limita la altura (400*16/9=711>640? no:
-- scale=min(40, 44.4)=40 → 640x360, centrado y=(400-360)/2=20).
spec("frame: fit 16:9 limita por ancho", function()
    local x, y, w, h = frame.fit(16, 9, 640, 400)
    eq(w, 640); eq(h, 360); eq(y, 20); eq(x, 0)
end)

spec("frame: fit 16:9 limita por alto", function()
    local x, y, w, h = frame.fit(16, 9, 400, 200)
    eq(w, 356); eq(h, 200); eq(y, 0); eq(x, 22)
end)

spec("frame: fit con entradas inválidas da rect vacío", function()
    local x, y, w, h = frame.fit(0, 9, 100, 100)
    eq(w, 0); eq(h, 0); eq(x, 0); eq(y, 0)
end)

spec("frame: barra de progreso llena/vacía/redondeo", function()
    eq(frame.progress_bar(5, 10, 4), "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x91\xe2\x96\x91")
    eq(frame.progress_bar(0, 10, 3), "\xe2\x96\x91\xe2\x96\x91\xe2\x96\x91")
    eq(frame.progress_bar(10, 10, 3), "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88")
    eq(frame.progress_bar(20, 10, 3), "\xe2\x96\x88\xe2\x96\x88\xe2\x96\x88", "clamp >1")
    eq(frame.progress_bar(nil, 10, 3), "\xe2\x96\x91\xe2\x96\x91\xe2\x96\x91")
    eq(frame.progress_bar(5, nil, 2), "\xe2\x96\x91\xe2\x96\x91", "stream sin dur")
end)

spec("frame: OSD con duración", function()
    local line = frame.osd_line("playing", 83, 296)
    eq(line, "\xe2\x96\xb6 01:23 / 04:56")
end)

spec("frame: OSD sin duración (stream)", function()
    local line = frame.osd_line("paused", 12, nil)
    eq(line, "\xe2\x8f\xb8 00:12")
end)

spec("frame: OSD stopped", function()
    local line = frame.osd_line("stopped", 0, 61)
    eq(line, "\xe2\x96\xa0 00:00 / 01:01")
end)

-- Biblioteca: fixture con archivos falsos de video y de otros tipos.
local TMP = os.getenv("TMPDIR") or "/tmp"
local DIR = TMP .. "/lane-video-spec"
os.execute("rm -rf " .. DIR .. " && mkdir -p " .. DIR)
for _, n in ipairs({ "beta.MKV", "alpha.mp4", "gamma.webm", "notas.txt", "cover.png", ".oculto.mkv" }) do
    local f = io.open(DIR .. "/" .. n, "w"); f:write("x"); f:close()
end

spec("library: solo videos, orden case-insensitive", function()
    local out = library.scan(DIR)
    eq(#out, 4, "filtra no-video")
    eq(out[1].path, DIR .. "/.oculto.mkv")
    eq(out[2].path, DIR .. "/alpha.mp4")
    eq(out[3].path, DIR .. "/beta.MKV")
    eq(out[4].path, DIR .. "/gamma.webm")
    eq(out[2].ext, "mp4")
    eq(out[3].title, "beta")
end)

spec("library: directorio inexistente da lista vacía", function()
    eq(#library.scan("/tmp/no-existe-video-xyz"), 0)
end)

spec("playlist: add_dir con is_video filtra y ordena", function()
    local pl = Playlist.new()
    local names = library.list_dir(DIR)
    local n = pl:add_dir(names, "video", fmt.is_video)
    eq(n, 4)
    eq(pl:current(), nil, "sin pista actual hasta navegar")
    local first = pl:next()
    assert(first and first.path:match("oculto"), "primera = alfabéticamente primera")
end)

print(("spec_video: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
