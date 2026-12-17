-- config.lua: persistencia de preferencias de laneter.
-- Archivo: ~/.config/laneter/config.lua
-- Formato:
--   return {
--       font_family = "DejaVu Sans Mono",
--       font_size = 11,
--       shell = "/bin/bash",
--       scrollback_lines = 2000,
--       cursor_blink = true,
--   }
--
-- Se cachea en memoria. Use save() para persistir.

local M = {}

local HOME = os.getenv("HOME") or "/"
local DIR  = HOME .. "/.config/laneter"
local PATH = DIR .. "/config.lua"

-- Defaults. Se usan si la clave no esta en el archivo.
M.DEFAULTS = {
    font_family      = "DejaVu Sans Mono",
    font_size        = 11,
    shell            = nil,     -- nil = usar $SHELL
    scrollback_lines = 2000,
    cursor_blink     = true,
    -- Apariencia. color_mode = "theme" usa los colores del tema de
    -- LANE (fg/bg). = "custom" usa los hex de abajo.
    color_mode       = "theme",
    text_color       = "#e0e0e0",
    bg_color         = "#141418",
    cursor_color     = "#e0e0e0",
    -- Atajos. Se guardan como tabla anidada {accion = "combo"}.
    -- keybindings.effective() mezcla esto con los defaults.
    keybindings      = nil,
}

local _cache = nil

function M.load()
    if _cache then return _cache end
    local chunk = loadfile(PATH)
    if not chunk then
        _cache = {}
        return _cache
    end
    local ok, t = pcall(chunk)
    if not ok or type(t) ~= "table" then
        _cache = {}
        return _cache
    end
    _cache = t
    return _cache
end

function M.get(key, default)
    local t = M.load()
    local v = t[key]
    if v == nil then
        if default ~= nil then return default end
        return M.DEFAULTS[key]
    end
    return v
end

function M.set(key, value)
    local t = M.load()
    t[key] = value
end

function M.save()
    local t = M.load()
    os.execute("mkdir -p '" .. DIR:gsub("'", "'\\''") .. "'")
    local f = io.open(PATH, "w")
    if not f then return false end
    f:write("-- Generado automaticamente por laneter.\n")
    f:write("return {\n")
    local keys = {}
    for k in pairs(t) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do
        local v = t[k]
        if v ~= nil then
            if type(v) == "table" then
                -- Sub-tabla (por ejemplo keybindings). Solo se
                -- serializan valores escalares string/number/bool.
                f:write(string.format("    %s = {\n", k))
                local subkeys = {}
                for sk in pairs(v) do subkeys[#subkeys + 1] = sk end
                table.sort(subkeys)
                for _, sk in ipairs(subkeys) do
                    local sv = v[sk]
                    if type(sv) == "string" then
                        f:write(string.format(
                            "        %s = %q,\n", sk, sv))
                    elseif type(sv) == "number" then
                        f:write(string.format(
                            "        %s = %s,\n", sk, tostring(sv)))
                    elseif type(sv) == "boolean" then
                        f:write(string.format(
                            "        %s = %s,\n", sk, tostring(sv)))
                    end
                end
                f:write("    },\n")
            elseif type(v) == "number" then
                f:write(string.format("    %s = %s,\n", k, tostring(v)))
            elseif type(v) == "boolean" then
                f:write(string.format("    %s = %s,\n", k, tostring(v)))
            else
                f:write(string.format("    %s = %q,\n", k, tostring(v)))
            end
        end
    end
    f:write("}\n")
    f:close()
    return true
end

function M.path()
    return PATH
end

-- Hot-reload (paridad con lib.config de LaneTK): dispara los
-- callbacks registrados cuando cambia ~/.config/laneter/config.lua.
-- inotify sobre el DIRECTORIO (no el archivo: un rename reemplaza el
-- inode y un watch del archivo quedaría sordo). Sin inotify,
-- sondeo de 200 ms. El contenido se invalida por hash, no por mtime:
-- es lo único que distingue un cambio real de una escritura inocua.
local _watch_cbs    = {}
local _watch_handle = nil
local _watch_timer  = nil
local _last_hash    = nil

local function _content_hash()
    local f = io.open(PATH, "rb")
    if not f then return nil end
    local data = f:read("*a")
    f:close()
    local h = 5381
    for i = 1, #data do
        h = (h * 33 + data:byte(i)) % 2147483647
    end
    return h
end

function M._watch_changed()
    local h = _content_hash()
    if h == _last_hash then return end
    _last_hash = h
    _cache = nil
    for _, c in ipairs(_watch_cbs) do
        pcall(c)
    end
end

function M.watch(srv, cb)
    if type(cb) ~= "function" then return end
    _watch_cbs[#_watch_cbs + 1] = cb
    if _watch_handle or _watch_timer then return end
    _last_hash = _content_hash()

    local ok, INotify = pcall(require, "lib.inotify")
    local handle
    if ok and INotify and INotify.watch then
        local bit = require("bit")
        handle = INotify.watch {
            srv  = srv,
            path = DIR,
            mask = bit.bor(INotify.MASK.CLOSE_WRITE, INotify.MASK.MOVED_TO,
                           INotify.MASK.CREATE, INotify.MASK.MODIFY),
            callback = function(name)
                if name == nil or name == "config.lua" then
                    M._watch_changed()
                end
            end,
        }
    end
    if handle then
        _watch_handle = handle
    else
        _watch_timer = srv:add_timer(200, M._watch_changed)
    end
end

function M.unwatch()
    if _watch_handle then _watch_handle:close() _watch_handle = nil end
    if _watch_timer then _watch_timer:cancel() _watch_timer = nil end
    _watch_cbs = {}
end

return M
