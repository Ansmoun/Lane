-- spec_library.lua: specs de lane-music (puro, sin X ni audio).
-- Uso: ./run tests/spec_library.lua
local library = require("src.music.library")

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)"):format(tostring(b), tostring(a), ctx or "")) end
end

spec("scan: filtra audio y ordena case-insensitive", function()
    local tracks = library.scan("/tmp/lane-music-test")
    eq(#tracks, 3)
    eq(tracks[1].path, "/tmp/lane-music-test/Album uno.flac")
    eq(tracks[2].path, "/tmp/lane-music-test/cancion.mp3")
    eq(tracks[3].path, "/tmp/lane-music-test/zz.opus")
    eq(tracks[1].title, "Album uno")
    eq(tracks[2].ext, "mp3")
end)

spec("scan: directorio sin audio devuelve tabla vacía", function()
    eq(#library.scan("/tmp/empty-lane-music"), 0)
end)

spec("scan: directorio inexistente devuelve vacío (sin crash)", function()
    eq(#library.scan("/no/existe/xx"), 0)
end)

print(("spec_library: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
