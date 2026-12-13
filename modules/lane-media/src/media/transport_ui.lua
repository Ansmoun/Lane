-- transport_ui.lua: UI de transporte compartida (B4).
--
-- UNA fila de controles para música y video: anterior / play-pausa /
-- siguiente, título de pista y tiempo "pos / dur". Consume tokens del
-- tema (theme.*_rgb) — cambiar de paleta no requiere tocar código.
--
--   local tui = require("src.media.transport_ui").new {
--       player = player, theme = T,
--   }
--   -- tui.widget es un Area lista para cualquier layout (Group,
--   -- Card, overlay...). tui:on_tick(pos, dur) refresca el tiempo.
--
-- Los colores salen del tema con fallback neutro: un tema sin tokens
-- de media no rompe la UI.

local W    = require("lib.widgets")
local fmt  = require("src.media.format")
local log  = require("lib.log")

local M = {}

local function rgb(T, name, fallback)
    local v = T and T[name]
    if type(v) == "table" and v[1] then return v end
    if type(v) == "string" then
        local G = require("lib.helpers.graphics")
        local r, g, b = G.hex_to_rgba(v)
        if r then return { r, g, b } end
    end
    return fallback
end

function M.new(opts)
    opts = opts or {}
    local player = opts.player
    local T      = opts.theme or {}
    if not player then
        log.warn("media", "transport_ui: sin player")
        return nil
    end

    local accent   = rgb(T, "accent_rgb",   { 0.84, 0.60, 0.13 })
    local fg       = rgb(T, "fg_rgb",       { 0.90, 0.90, 0.90 })
    local bg_soft  = rgb(T, "bg_card_rgb",  { 0.16, 0.16, 0.16 })

    local self = setmetatable({}, { __index = M })

    self.title_lbl = W.Text.new {
        text = "—", font = "DejaVu Sans 10",
        r = fg[1], g = fg[2], b = fg[3],
        align = "center", valign = "center",
        min_width = 160, max_width = 320,
    }
    self.time_lbl = W.Text.new {
        text = "--:--", font = "DejaVu Sans Mono 9",
        r = fg[1] * 0.8, g = fg[2] * 0.8, b = fg[3] * 0.8,
        align = "center", valign = "center",
    }

    local btn_fg  = { fg[1], fg[2], fg[3] }
    local btn_bg  = { bg_soft[1], bg_soft[2], bg_soft[3] }

    local function flatbtn(label, cb, color)
        return W.Button.new {
            text = label, font = "DejaVu Sans Bold 11",
            flat = true,
            color_normal = btn_bg,
            color_text = color or btn_fg,
            padding_x = 12, padding_y = 6,
            on_click = cb,
        }
    end

    self.prev_btn = flatbtn("⏮", function() player:prev() end)
    self.play_btn = flatbtn("▶", function() player:toggle() end, accent)
    self.next_btn = flatbtn("⏭", function() player:next() end)

    self.widget = W.Group.new {
        orientation = "horizontal",
        spacing = 8,
        padding = 6,
        children = {
            { widget = self.prev_btn,  weight = 0 },
            { widget = self.play_btn,  weight = 0 },
            { widget = self.next_btn,  weight = 0 },
            { widget = self.title_lbl, weight = 0 },
            { widget = self.time_lbl,  weight = 0 },
        },
    }

    -- Refresco de icono y título con los callbacks del player.
    local function refresh_state(state)
        self.play_btn:set_text(state == "playing" and "⏸" or "▶")
    end
    local function refresh_track(track)
        if track then
            self.title_lbl:set_text(track.title or track.path or "—")
        else
            self.title_lbl:set_text("—")
        end
    end

    -- Conectar SIN pisar callbacks que el frontal ya hubiera puesto:
    -- encadenamos.
    local user_on_state, user_on_track, user_on_tick =
        player.on_state, player.on_track, player.on_tick
    player.on_state = function(s)
        refresh_state(s)
        if user_on_state then user_on_state(s) end
    end
    player.on_track = function(t)
        refresh_track(t)
        if user_on_track then user_on_track(t) end
    end
    self._user_on_tick, player.on_tick = player.on_tick, function(pos, dur)
        self.time_lbl:set_text(fmt.osd_time(pos, dur))
        if self._user_on_tick then self._user_on_tick(pos, dur) end
    end

    -- Estado inicial.
    refresh_state(player.state)
    refresh_track(player.playlist and player.playlist:current())

    return self
end

-- Refresco manual del tiempo (los frontales llaman player:poll()).
function M:refresh_time(pos, dur)
    self.time_lbl:set_text(fmt.osd_time(pos, dur))
end

return M
