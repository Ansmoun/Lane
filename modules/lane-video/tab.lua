-- tab.lua: tab del reproductor de video (frontal 2 de lane-media).
--
-- Lienzo placeholder (src.video.canvas) + fila de transporte
-- compartida (lane-media transport_ui) + tabla de pistas. El backend
-- se elige por env LANE_VIDEO_BACKEND (default "null" hasta que el
-- COORD apruebe libmpv, issue coord- #9).

local W        = require("lib.widgets")
local Table    = require("lib.widgets.table")
local Player   = require("src.media.player")
local Playlist = require("src.media.playlist")
local transport = require("src.media.transport_ui")
local library  = require("src.video.library")
local Canvas   = require("src.video.canvas")
local log      = require("lib.log")

local M = {}

function M.new(srv, T, opts)
    opts = opts or {}
    local dir = opts.dir or "."

    local videos = library.scan(dir)
    local pl = Playlist.new()
    for _, v in ipairs(videos) do pl:add(v.path, { title = v.title }) end
    log.info("video", "%d videos en %s", #videos, dir)

    local canvas = Canvas.new { theme = T, min_height = 200 }

    local player = Player.new {
        backend = opts.backend or os.getenv("LANE_VIDEO_BACKEND") or "null",
        kind = "video",
        playlist = pl,
        srv = srv,
        on_tick = function() canvas:damage() end,
        on_state = function() canvas:damage() end,
        on_track = function() canvas:damage() end,
    }
    player:start_polling(250)

    local tui = transport.new { player = player, theme = T }

    local table_w = Table.new {
        theme = T,
        cols = {
            { key = "title", label = "Título" },
            { key = "ext",   label = "Formato", width = 70, align = "right" },
        },
        visible_rows = 8,
        row_height = 22,
        on_double = function(item)
            player:load(item.path)
            player:play()
        end,
        on_select = function(item)
            player:load(item.path)
        end,
    }
    table_w:set_items(videos)

    local root = W.Group.new {
        orientation = "vertical",
        spacing = 6,
        padding = 10,
        children = {
            { widget = canvas,    weight = 1 },
            { widget = tui.widget, weight = 0 },
            { widget = table_w,   weight = 0 },
        },
    }

    -- Teclado: Enter reproduce, Space toggle, n/p navegan,
    -- Left/Right buscan ±10 s.
    root.on_key = function(_, key)
        if not key.pressed then return false end
        local n = key.name
        if n == "Return" then
            local it = table_w:get_selected()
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
        elseif n == "f" or n == "F11" then
            if opts.toggle_fullscreen then opts.toggle_fullscreen(); return true end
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
