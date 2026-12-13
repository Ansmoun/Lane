-- app.lua: demo E2E del transporte compartido (B4).
--
--   ./run app.lua <directorio> [--duration-ms=N]
--
-- Abre una ventana con la fila de transporte sobre una playlist de
-- audio del directorio dado, con backend null (no suena nada: la UI
-- y el estado son lo que se verifica). Env LANE_MEDIA_BACKEND para
-- probar otro backend registrado.

local App    = require("lib.app")
local W      = require("lib.widgets")
local Player   = require("src.media.player")
local Playlist = require("src.media.playlist")
local fmt      = require("src.media.format")

local dir = nil
local duration_ms = nil
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or nil

local function list_audio(d)
    local out = {}
    local p = io.popen(("ls -1 %q 2>/dev/null"):format(d))
    if p then
        for line in p:lines() do
            if fmt.is_audio(line) then out[#out + 1] = d .. "/" .. line end
        end
        p:close()
    end
    table.sort(out)
    return out
end

local app = App.new {
    name  = "media-demo",
    title = "LANE \xe2\x80\x94 lane-media demo",
    width = 520, height = 120,
    build = function(srv, T)
        local pl = Playlist.new()
        if dir then pl:add_dir(list_audio(dir), "audio", fmt.is_audio) end
        if pl:count() == 0 then
            -- Sin medios: dos pistas falsas igualmente (backend null
            -- no toca archivos).
            pl:add("/demo/pista-uno.mp3")
            pl:add("/demo/pista-dos.flac")
        end

        local player = Player.new {
            backend = os.getenv("LANE_MEDIA_BACKEND") or "null",
            kind = "audio",
            playlist = pl,
            srv = srv,
        }
        player:start_polling(250)

        local tui = require("src.media.transport_ui").new {
            player = player, theme = T,
        }

        local root = W.Group.new {
            orientation = "vertical",
            spacing = 8,
            padding = 16,
            children = {
                { widget = W.Text.new {
                    text = "lane-media \xe2\x80\x94 transporte compartido (backend " ..
                        (os.getenv("LANE_MEDIA_BACKEND") or "null") .. ")",
                    font = "DejaVu Sans 9",
                    r = T.fg_rgb[1] * 0.7, g = T.fg_rgb[2] * 0.7, b = T.fg_rgb[3] * 0.7,
                    align = "left", valign = "center",
                }, weight = 0 },
                { widget = tui.widget, weight = 0 },
            },
        }

        -- Demo: arranca la primera pista sola.
        player:play_current()

        if duration_ms then
            srv:add_timeout(duration_ms, function() app.srv:stop() end)
        end

        return {
            widget = root,
            stop = function() player:shutdown() end,
        }
    end,
}

app:run()
