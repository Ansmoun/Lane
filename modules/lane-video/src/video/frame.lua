-- frame.lua: helpers puros del lienzo de video (B3).
--
-- Sin X ni decodificación: geometría del letterbox, barra de
-- progreso y línea de OSD. Specs directos, como format.lua.

local M = {}

-- Rectángulo centrado que encaja un contenido iw x ih en un área
-- cw x ch, preservando aspecto. Para el placeholder el contenido es
-- 16:9 (fit(16, 9, ...)).
function M.fit(iw, ih, cw, ch)
    if not (iw > 0 and ih > 0 and cw > 0 and ch > 0) then
        return 0, 0, 0, 0
    end
    local scale = math.min(cw / iw, ch / ih)
    local w = math.max(1, math.floor(iw * scale + 0.5))
    local h = math.max(1, math.floor(ih * scale + 0.5))
    return math.floor((cw - w) / 2), math.floor((ch - h) / 2), w, h
end

-- Bloques de la barra de progreso (UTF-8).
local B_FULL = "\xe2\x96\x88"  -- █
local B_EMPTY = "\xe2\x96\x91" -- ░

-- Barra de progreso de N segmentos: "████░░░". Duración nil o <=0
-- => barra vacía (stream sin duración conocida). pos y dur fuera de
-- rango se recortan.
function M.progress_bar(pos, dur, n)
    n = n or 20
    local frac = 0
    if type(dur) == "number" and dur > 0 and type(pos) == "number" then
        frac = pos / dur
        if frac < 0 then frac = 0 elseif frac > 1 then frac = 1 end
    end
    local full = math.floor(frac * n + 0.5)
    return B_FULL:rep(full) .. B_EMPTY:rep(n - full)
end

-- Glifo de estado para el OSD (mismos símbolos que transport_ui).
local GLYPH = {
    playing = "\xe2\x96\xb6", -- ▶
    paused  = "\xe2\x8f\xb8", -- ⏸
    stopped = "\xe2\x96\xa0", -- ■
}

-- Línea de OSD: "<glifo> pos / dur". Duración nil (stream) => sin dur.
function M.osd_line(state, pos, dur)
    local g = GLYPH[state] or GLYPH.stopped
    local fmt = require("src.media.format")
    if type(dur) == "number" and dur > 0 then
        return g .. " " .. fmt.fmt_time(pos or 0) .. " / " .. fmt.fmt_time(dur)
    end
    return g .. " " .. fmt.fmt_time(pos or 0)
end

return M
