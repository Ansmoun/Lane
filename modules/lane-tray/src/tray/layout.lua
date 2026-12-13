-- layout.lua: geometría pura del systray (sin X). Testeable sin X.
local M = {}

function M.slot_x(index, icon, pad, gap)
    return pad + (index - 1) * (icon + gap)
end

function M.strip_width(n, icon, pad, gap)
    if n <= 0 then return icon + pad * 2 end
    return pad * 2 + n * icon + (n - 1) * gap
end

function M.strip_height(icon, pad)
    return icon + pad * 2
end

function M.top_right_x(screen_w, strip_w, margin)
    return screen_w - strip_w - (margin or 0)
end

return M
