-- spec_keys.lua: contrato de teclado de tab.lua (puro, sin X ni audio).
-- Stubea las dependencias pesadas (widgets, player, transport) y verifica
-- que root.on_key enruta cada tecla al método correcto del player.
-- Uso: ./run tests/spec_keys.lua

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": "
        .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)")
        :format(tostring(b), tostring(a), ctx or "")) end
end

local TRACKS = {
    { path = "/tmp/a.mp3",  title = "a", ext = "mp3"  },
    { path = "/tmp/b.flac", title = "b", ext = "flac" },
}

local selected = TRACKS[1]

package.loaded["lib.widgets"] = {
    Group = { new = function(spec) return {} end },
}
package.loaded["lib.widgets.table"] = {
    new = function(spec)
        return {
            set_items = function() end,
            get_selected = function() return selected end,
        }
    end,
}

local player_calls
local function fake_player()
    player_calls = {}
    return {
        load       = function(_, p) player_calls[#player_calls+1] = { "load", p } end,
        play       = function()     player_calls[#player_calls+1] = { "play" } end,
        toggle     = function()     player_calls[#player_calls+1] = { "toggle" } end,
        next       = function()     player_calls[#player_calls+1] = { "next" } end,
        prev       = function()     player_calls[#player_calls+1] = { "prev" } end,
        seek       = function(_, d) player_calls[#player_calls+1] = { "seek", d } end,
        start_polling = function() end,
        shutdown   = function() end,
    }
end

package.loaded["src.media.player"] = {
    new = function(cfg) return fake_player() end,
}
package.loaded["src.media.playlist"] = {
    new = function() return { add = function() end } end,
}
package.loaded["src.media.transport_ui"] = {
    new = function() return { widget = {} } end,
}
package.loaded["src.music.library"] = {
    scan = function() return TRACKS end,
}
package.loaded["lib.log"] = {
    info = function() end, warn = function() end,
}

local tab = require("tab")

local t  -- instancia del tab (se crea tras los stubs)
local function press(name)
    return t.widget.on_key({}, { pressed = true, name = name })
end
local function last()
    return player_calls[#player_calls]
end

t = tab.new({}, {}, { dir = "/x", backend = "null" })

spec("Return reproduce la selección", function()
    eq(press("Return"), true)
    eq(last()[1], "play")
    eq(player_calls[#player_calls-1][2], "/tmp/a.mp3", "load de la seleccionada")
end)

spec("Space alterna play/pausa", function()
    eq(press("space"), true)
    eq(last()[1], "toggle")
end)

spec("n y p navegan la playlist", function()
    eq(press("n"), true); eq(last()[1], "next")
    eq(press("p"), true); eq(last()[1], "prev")
end)

spec("Left/Right buscan ±10 s", function()
    eq(press("Left"), true);  eq(last()[2], -10, "seek izquierda")
    eq(press("Right"), true); eq(last()[2], 10, "seek derecha")
end)

spec("tecla no ligada devuelve false", function()
    eq(press("F5"), false)
end)

spec("Return sin selección no consume", function()
    selected = nil
    eq(press("Return"), false)
    eq(last()[1], "seek", "no se llamó play de nuevo")
end)

print(("spec_keys: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
