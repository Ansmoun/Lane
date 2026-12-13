-- tab.lua: tab del reproductor de música (frontal 1 de lane-media).
--
-- Tabla de pistas (LaneTK Table) + fila de transporte compartida
-- (lane-media transport_ui). Data-driven: nada cableado; el backend
-- se elige por env LANE_MUSIC_BACKEND (o el que App pase en opts).

local W          = require("lib.widgets")
local Table      = require("lib.widgets.table")
local Player     = require("src.media.player")
local Playlist   = require("src.media.playlist")
local transport  = require("src.media.transport_ui")
local library    = require("src.music.library")
local log        = require("lib.log")

local M = {}

function M.new(srv, T, opts)
    opts = opts or {}
    local dir = opts.dir or "."

    local tracks = library.scan(dir)
    local pl = Playlist.new()
    for _, t in ipairs(tracks) do pl:add(t.path, { title = t.title }) end
    log.info("music", "%d pistas en %s", #tracks, dir)

    local player = Player.new {
        backend = opts.backend or os.getenv("LANE_MUSIC_BACKEND") or "null",
        kind = "audio",
        playlist = pl,
        srv = srv,
    }
    player:start_polling(250)

    local tui = transport.new { player = player, theme = T }

    local table_w = Table.new {
        theme = T,
        cols = {
            { key = "title", label = "Título" },
            { key = "ext",   label = "Formato", width = 70, align = "right" },
        },
        visible_rows = 10,
        row_height = 22,
        on_double = function(item)
            player:load(item.path)
            player:play()
        end,
        on_select = function(item)
            player:load(item.path)
        end,
    }
    table_w:set_items(tracks)

    local root = W.Group.new {
        orientation = "vertical",
        spacing = 6,
        padding = 10,
        children = {
            { widget = tui.widget, weight = 0 },
            { widget = table_w,    weight = 1 },
        },
    }

    local function selected_track()
        return table_w:get_selected()
    end

    -- Teclado: Enter reproduce, Space toggle, n/p navegan,
    -- Left/Right buscan ±10 s.
    root.on_key = function(_, key)
        if not key.pressed then return false end
        local n = key.name
        if n == "Return" then
            local it = selected_track()
            if it then player:load(it.path); player:play(); return true end
        elseif n == "space" then
            player:toggle(); return true
        elseif n == "n" then
            player:next(); return true
        elseif n == "p" then
            player:prev(); return true
        elseif n == "Left" then
            player:seek(-10); return true
        elseif n == "Right" then
            player:seek(10); return true
        end
        return false
    end

    return {
        widget = root,
        player = player,
        stop = function() player:shutdown() end,
    }
end

return M
