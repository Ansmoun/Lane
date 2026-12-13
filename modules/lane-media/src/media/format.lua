-- format.lua: helpers puros de lane-media.
--
-- Formato de tiempos, filtros de extensión y duration legible. Sin
-- dependencias: specs directos.

local M = {}

M.AUDIO_EXT = { mp3=true, flac=true, ogg=true, oga=true, opus=true,
                wav=true, m4a=true, aac=true, wma=true }
M.VIDEO_EXT = { mp4=true, mkv=true, webm=true, avi=true, mov=true,
                flv=true, wmv=true, ts=true, m4v=true, mpg=true, mpeg=true }

function M.is_audio(name)
    local ext = (name or ""):lower():match("%.([%w]+)$")
    return ext and M.AUDIO_EXT[ext] or false
end

function M.is_video(name)
    local ext = (name or ""):lower():match("%.([%w]+)$")
    return ext and M.VIDEO_EXT[ext] or false
end

-- Segundos -> "MM:SS" o "H:MM:SS" (como reproductores convencionales).
function M.fmt_time(secs)
    if type(secs) ~= "number" or secs < 0 or secs ~= secs then return "--:--" end
    local total = math.floor(secs + 0.5)
    local h = math.floor(total / 3600)
    local m = math.floor((total % 3600) / 60)
    local s = total % 60
    if h > 0 then
        return ("%d:%02d:%02d"):format(h, m, s)
    end
    return ("%02d:%02d"):format(m, s)
end

-- "posición / duración" para el OSD: "01:23 / 04:56".
-- Duración nil (stream) => "01:23".
function M.osd_time(pos, dur)
    if type(dur) == "number" and dur > 0 then
        return M.fmt_time(pos) .. " / " .. M.fmt_time(dur)
    end
    return M.fmt_time(pos)
end

return M
