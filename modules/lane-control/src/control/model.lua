-- model.lua: modelo puro de lane-control (sin UI ni X).
--
-- Convierte el schema de lib.config en filas navegables y aplica
-- cambios de valor por tipo. Todo testeable sin LaneTK salvo
-- options_for con paletas (se inyecta la lista).

local M = {}

-- Secciones (primer segmento de cada dot-path del schema), orden
-- alfabético. La sección "theme" va primero: es la más usada.
function M.sections(schema)
    local seen, out = {}, {}
    for path in pairs(schema) do
        local sec = path:match("^([%w_]+)%.") or path
        if not seen[sec] then
            seen[sec] = true
            out[#out + 1] = sec
        end
    end
    table.sort(out, function(a, b)
        if (a == "theme") ~= (b == "theme") then return a == "theme" end
        return a < b
    end)
    return out
end

-- Claves de una sección: { path = "...", tipo = "boolean|number|string|table?" }
-- ordenadas por path. Las de tipo "table" se marcan read_only.
function M.keys_of_section(schema, section)
    local out = {}
    for path, tipo in pairs(schema) do
        local sec = path:match("^([%w_]+)%.") or path
        if sec == section then
            out[#out + 1] = {
                path = path,
                tipo = tipo,
                read_only = (tipo == "table"),
            }
        end
    end
    table.sort(out, function(a, b) return a.path < b.path end)
    return out
end

-- Nuevo valor tras una acción. delta: +1/-1 para números.
-- Devuelve valor, nil; o nil, "no editable".
function M.adjust(value, tipo, delta, options)
    local base = tipo:gsub("%?$", "")
    if base == "boolean" then
        return not value
    elseif base == "number" then
        local step = 1
        if value and math.abs(value) < 2 and value ~= 0 then step = 0.5 end
        local v = (value or 0) + (delta or step) * step
        if v < 0 then v = 0 end
        return v
    elseif base == "string" then
        if options and #options > 1 then
            local idx = 0
            for i, o in ipairs(options) do
                if o == value then idx = i break end
            end
            local nxt = options[(idx % #options) + 1]
            return nxt
        end
        return value
    end
    return nil, "tipo no editable: " .. tipo
end

-- Opciones conocidas por dot-path (ciclar con Enter). Las paletas
-- llegan del caller ( LaneTK theme.list_palettes ) para no acoplar.
function M.options_for(path, palette_names)
    local KNOWN = {
        ["bar.theme"]          = { "dock", "kde", "win10", "islands", "arrow", "underline", "compact" },
        ["bar.visibility"]     = { "always", "smart", "hidden" },
        ["bar.position"]       = { "top", "bottom", "left", "right" },
        ["launcher.theme"]     = { "sidebar", "minimal" },
        ["launcher.anchor"]    = { "dock", "monitor-center", "cursor", "start" },
        ["apps.terminal"]      = { "laneter" },
        ["screenshot.format"]  = { "png", "jpg" },
        ["screenshot.rec.quality"] = { "low", "mid", "high" },
        ["screenshot.rec.preset"]  = { "ultrafast", "veryfast", "fast", "medium" },
    }
    if path == "theme.palette" then
        return palette_names
    end
    return KNOWN[path]
end

-- Schema derivado de lib.config.DEFAULTS (público) + suplemento de
-- las claves opcionales (default nil, invisible en un walk). Cuando
-- ALFA exporte config.M.SCHEMA, esto se reemplaza por lectura directa.
local SUPPLEMENT = {
    ["bar.monitor"]       = "string?",
    ["bar.follow_cursor"] = "boolean?",
    ["bar.position"]      = "string?",
    ["bar.height"]        = "number?",
    ["launcher.size"]     = "table",
    ["theme.palette"]     = "string?",
    ["apps.browser"]      = "string?",
    ["session.wm"]        = "string?",
    ["session.logout_cmd"] = "string?",
    ["screenshot.dir"]    = "string?",
}

local function walk(t, prefix, out)
    for k, v in pairs(t) do
        local path = prefix and (prefix .. "." .. k) or k
        if type(v) == "table" then
            walk(v, path, out)
        else
            out[path] = type(v):gsub("^string$", "string")
        end
    end
end

-- Devuelve { [dot-path] = tipo } del schema efectivo.
function M.schema_from_config(cfg)
    cfg = cfg or {}
    local ok, lib = pcall(require, "lib.config")
    local defaults = (ok and lib and lib.DEFAULTS) or {}
    local out = {}
    walk(defaults, nil, out)
    for p, t in pairs(SUPPLEMENT) do out[p] = t end
    return out
end

-- Valor por defecto de una ruta "a.b.c" según lib.config.DEFAULTS
-- (nil si la ruta no existe o el default es una tabla).
function M.default_of(path)
    local ok, lib = pcall(require, "lib.config")
    if not ok or not lib or not lib.DEFAULTS then return nil end
    local node = lib.DEFAULTS
    for part in (path or ""):gmatch("[^%.]+") do
        if type(node) ~= "table" then return nil end
        node = node[part]
        if node == nil then return nil end
    end
    if type(node) == "table" then return nil end
    return node
end

-- Representación corta del valor para la lista.
function M.fmt(value)
    if value == nil then return "(nil)" end
    if type(value) == "boolean" then return tostring(value) end
    if type(value) == "table" then return "(tabla)" end
    if type(value) == "number" then return tostring(value) end
    return '"' .. tostring(value) .. '"'
end

return M
