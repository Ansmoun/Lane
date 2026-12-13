-- spec_keys.lua: contrato de teclado de tab.lua (puro, sin X ni backend).
-- Stubea widgets/player/canvas/library y verifica el enrutado de teclas,
-- incluido f/F11 → opts.toggle_fullscreen.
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

local VIDEOS = {
    { path = "/tmp/a.mp4",  title = "a", ext = "mp4" },
    { path = "/tmp/b.mkv",  title = "b", ext = "mkv" },
}

local selected = VIDEOS[1]

package.loaded["lib.widgets"] = {
    Group = { new = function() return {} end },
}
package.loaded["lib.widgets.table"] = {
    new = function()
        return {
            set_items = function() end,
            get_selected = function() return selected end,
        }
    end,
}
package.loaded["src.video.library"] = {
    scan = function() return VIDEOS end,
}
package.loaded["src.video.canvas"] = {
    new = function() return { damage = function() end } end,
}

local player_calls
package.loaded["src.media.player"] = {
    new = function(cfg)
        player_calls = {}
        return {
            load          = function(_, p) player_calls[#player_calls+1] = { "load", p } end,
            play          = function()     player_calls[#player_calls+1] = { "play" } end,
            toggle        = function()     player_calls[#player_calls+1] = { "toggle" } end,
            next          = function()     player_calls[#player_calls+1] = { "next" } end,
            prev          = function()     player_calls[#player_calls+1] = { "prev" } end,
            seek          = function(_, d) player_calls[#player_calls+1] = { "seek", d } end,
            start_polling = function() end,
            shutdown      = function() end,
        }
    end,
}
package.loaded["src.media.playlist"] = {
    new = function() return { add = function() end } end,
}
package.loaded["src.media.transport_ui"] = {
    new = function() return { widget = {} } end,
}
package.loaded["lib.log"] = { info = function() end, warn = function() end }

local tab = require("tab")

local t
local function press(name, mods)
    return t.widget.on_key({}, { pressed = true, name = name, mods = mods })
end
local function last()
    return player_calls[#player_calls]
end

spec("Return reproduce la selección", function()
    t = tab.new({}, {}, { dir = "/x", backend = "null" })
    eq(press("Return"), true)
    eq(last()[1], "play")
    eq(player_calls[#player_calls-1][2], "/tmp/a.mp4", "load de la seleccionada")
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

spec("f alterna pantalla completa", function()
    local called = 0
    t = tab.new({}, {}, { dir = "/x", backend = "null",
        toggle_fullscreen = function() called = called + 1 end })
    eq(press("f"), true)
    eq(press("F11"), true)
    eq(called, 2, "dos toggles")
end)

spec("f sin toggle_fullscreen no consume", function()
    t = tab.new({}, {}, { dir = "/x", backend = "null" })
    eq(press("f"), false)
end)

spec("tecla no ligada devuelve false", function()
    eq(press("F5"), false)
end)

print(("spec_keys: %d ok, %d fallan"):format(passed, failed))
os.exit(failed == 0 and 0 or 1)
