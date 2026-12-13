-- tab.lua: tab del editor de texto (lane-edit).
--
-- TextArea (LaneTK) + barra de estado + búsqueda (Ctrl+F). Abrir/
-- guardar por io (archivos locales). Esc cierra; Ctrl+S guarda;
-- Ctrl+F abre la fila de búsqueda; Enter en búsqueda busca siguiente.

local W        = require("lib.widgets")
local TextArea = require("lib.widgets.textarea")
local log      = require("lib.log")

local M = {}

function M.new(srv, T, opts)
    opts = opts or {}
    local path = opts.path
    local dirty = false

    local content = ""
    if path then
        local f = io.open(path, "r")
        if f then
            content = f:read("*a") or ""
            f:close()
        else
            log.warn("edit", "no se puede abrir %s (nuevo archivo)", tostring(path))
        end
    end

    local ta = TextArea.new {
        theme = T, text = content, focused = true,
        visible_lines = 18,
        on_change = function() dirty = true end,
    }

    local status = W.Text.new {
        text = path and (path .. " — listo") or "(sin archivo)",
        font = "DejaVu Sans 9",
        r = T.fg_rgb[1] * 0.7, g = T.fg_rgb[2] * 0.7, b = T.fg_rgb[3] * 0.7,
        align = "left", valign = "center",
    }
    local search_input = W.TextInput.new {
        font = "DejaVu Sans Mono 10",
        min_width = 200, min_height = 24,
        color_bg = "#1d2021",
        on_submit = function(text)
            local ok = ta:search_next(text)
            status:set_text(ok and ("encontrado: " .. text) or ("sin match: " .. text))
        end,
        on_cancel = function() search_input.focused = false; ta.focused = true end,
    }
    local search_row = W.Group.new {
        orientation = "horizontal",
        spacing = 6,
        padding = 0,
        children = {
            { widget = W.Text.new { text = "buscar:", font = "DejaVu Sans 9",
              r = T.fg_rgb[1] * 0.7, g = T.fg_rgb[2] * 0.7, b = T.fg_rgb[3] * 0.7,
              valign = "center" }, weight = 0 },
            { widget = search_input, weight = 0 },
            { widget = W.Text.new { text = "", }, weight = 1 },
        },
    }

    local function set_status()
        local name = path or "(sin archivo)"
        status:set_text(("%s%s — %d líneas"):format(
            name, dirty and " ●" or "", #ta.lines))
    end

    local function save()
        if not path then
            status:set_text("sin ruta: usa lane-edit <archivo>")
            return
        end
        local f = io.open(path, "w")
        if not f then
            status:set_text("ERROR al guardar " .. path)
            return
        end
        f:write(ta:get_text())
        f:close()
        dirty = false
        set_status()
    end

    local function mark()
        set_status()
        ta:damage()
    end

    set_status()

    local root = W.Group.new {
        orientation = "vertical",
        spacing = 6,
        padding = 8,
        children = {
            { widget = ta,         weight = 1 },
            { widget = search_row, weight = 0 },
            { widget = status,     weight = 0 },
        },
    }

    root.on_key = function(_, key)
        if not key.pressed then return false end
        if key.name == "s" and key.mods and key.mods.ctrl then
            save(); return true
        elseif key.name == "f" and key.mods and key.mods.ctrl then
            search_input:set_text("")
            search_input.focused = true
            ta.focused = false
            mark(); return true
        elseif key.name == "Escape" then
            search_input.focused = false
            ta.focused = true
            mark(); return true
        end
        return false
    end

    return {
        widget = root,
        textarea = ta,
        save = save,
        is_dirty = function() return dirty end,
    }
end

return M
