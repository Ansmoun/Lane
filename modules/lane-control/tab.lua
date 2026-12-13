-- tab.lua: tab de lane-control — configuración del entorno (L2 UI).
--
-- Navegación lateral por secciones del schema de lib.config, filas de
-- claves con edición por tipo (Space/Enter toggle o ciclar, Left/Right
-- ajusta números, Backspace borra en strings). Sin un solo
-- os.execute: los cambios van por config.write + config.reload, y las
-- apps con config.watch se actualizan solas.

local W      = require("lib.widgets")
local Area   = require("lib.area")
local cairo  = require("lib.cairo")
local pango  = require("lib.pango")
local config = require("lib.config")
local theme  = require("lib.theme")
local model  = require("src.control.model")
local G      = require("lib.helpers.graphics")
local log    = require("lib.log")

local Canvas = setmetatable({}, { __index = Area })
Canvas.__index = Canvas

local SEC_W = 170
local ROW_H = 26

function Canvas.new(opts)
    opts = opts or {}
    local self = setmetatable(Area.new(opts), Canvas)
    self.theme = opts.theme or {}
    self.schema = opts.schema or {}
    self.sections = model.sections(self.schema)
    self.sec_idx = 1
    self.key_idx = 1
    self.flash = nil       -- texto de feedback temporal
    self._pal_cache = {}   -- nombre -> colores (swatches de theme.palette)
    self.picker_open = false
    self._palette_names = nil
    self.min_w, self.max_w = 480, 10000
    self.min_h, self.max_h = 320, 10000
    return self
end

function Canvas:keys()
    return model.keys_of_section(self.schema, self.sections[self.sec_idx] or "")
end

function Canvas:current()
    local ks = self:keys()
    return ks[self.key_idx]
end

function Canvas:move_key(d)
    local ks = self:keys()
    if #ks == 0 then return end
    self.key_idx = self.key_idx + d
    if self.key_idx < 1 then self.key_idx = #ks
    elseif self.key_idx > #ks then self.key_idx = 1 end
    self:damage()
end

function Canvas:move_section(d)
    self.sec_idx = self.sec_idx + d
    if self.sec_idx < 1 then self.sec_idx = #self.sections
    elseif self.sec_idx > #self.sections then self.sec_idx = 1 end
    self.key_idx = 1
    self:damage()
end

-- Aplica un cambio: escribe y recarga; devuelve texto de feedback.
function Canvas:apply(path, value)
    local ok, err = config.write(path, value)
    if not ok then
        log.warn("control", "write %s: %s", path, tostring(err))
        return "ERROR al escribir"
    end
    config.reload()
    if path == "theme.palette" then self._pal_cache = {} end
    return "escrito: " .. path .. " = " .. model.fmt(value)
end

function Canvas:act(delta)
    local k = self:current()
    if not k or k.read_only then return end
    local palettes = nil
    if k.path == "theme.palette" then
        local ok_t, th = pcall(require, "lib.theme")
        if ok_t and th.list_palettes then
            local ok_p, list = pcall(th.list_palettes)
            if ok_p and type(list) == "table" then palettes = list end
        end
    end
    local opts = model.options_for(k.path, palettes)
    local cur = config.get()
    local value = cur
    for seg in k.path:gmatch("[^%.]+") do
        value = value and value[seg]
    end
    local nv, err = model.adjust(value, k.tipo, delta, opts)
    if nv == nil and err then self.flash = err; self:damage() return end
    self.flash = self:apply(k.path, nv)
    self:damage()
end

-- Restaura el valor por defecto de la clave actual (tecla Delete).
function Canvas:reset_default()
    local k = self:current()
    if not k or k.read_only then return end
    local d = model.default_of(k.path)
    if d == nil then
        self.flash = "sin default: " .. k.path
        self:damage()
        return
    end
    self.flash = self:apply(k.path, d)
    self:damage()
end

-- Edición de texto libre: solo para strings (sin opciones conocidas).
function Canvas:type_char(ch)
    local k = self:current()
    if not k or k.read_only then return end
    local base = k.tipo:gsub("%?$", "")
    if base ~= "string" then return end
    if model.options_for(k.path) then return end
    local cur = config.get()
    local value = cur
    for seg in k.path:gmatch("[^%.]+") do value = value and value[seg] end
    local nv = tostring(value or "") .. ch
    self.flash = self:apply(k.path, nv)
    self:damage()
end

function Canvas:backspace()
    local k = self:current()
    if not k or k.read_only then return end
    local base = k.tipo:gsub("%?$", "")
    if base ~= "string" then return end
    if model.options_for(k.path) then return end
    local cur = config.get()
    local value = cur
    for seg in k.path:gmatch("[^%.]+") do value = value and value[seg] end
    local s = tostring(value or "")
    if #s == 0 then return end
    local nv = s:sub(1, -2)
    self.flash = self:apply(k.path, #nv > 0 and nv or nil)
    self:damage()
end

-- Teclado: devuelve true si consumió la tecla.
function Canvas:on_key(n)
    if type(n) == "table" then n = n.pressed == false and nil or n.name end
    if type(n) ~= "string" then return false end
    if n == "Up" then self:move_key(-1); return true
    elseif n == "Down" then self:move_key(1); return true
    elseif n == "Left" then self:act(-1); return true
    elseif n == "Right" then self:act(1); return true
    elseif n == "Return" or n == "space" then self:act(nil); return true
    elseif n == "BackSpace" then self:backspace(); return true
    elseif n == "Delete" then self:reset_default(); return true
    elseif n == "p" then
        local k = self:current()
        if k and k.path == "theme.palette" then
            self.picker_open = not self.picker_open
            self:damage()
            return true
        end
        self:type_char(n)
        return true
    elseif #n == 1 then self:type_char(n); return true
    end
    return false
end

-- Clic: selecciona la fila bajo el cursor y aplica su acción
-- (toggle/ciclar). Igual que Enter sobre esa fila.
function Canvas:on_mouse_press(mx, my, button)
    if button ~= 1 then return end
    local ks = self:keys()
    if #ks == 0 then return end
    local i = math.floor((my - 12) / ROW_H) + 1
    -- Clic dentro del catálogo abierto (filas bajo las claves).
    if self.picker_open and i > #ks then
        local names = self:palette_names()
        local pi = i - #ks
        if pi >= 1 and pi <= #names then
            self.flash = self:apply("theme.palette", names[pi])
            self.picker_open = false
            self:damage()
        end
        return
    end
    if i < 1 or i > #ks then return end
    local k = ks[i]
    -- Segundo clic sobre theme.palette: despliega/oculta el catálogo.
    if k.path == "theme.palette" and self.key_idx == i then
        self.picker_open = not self.picker_open
        self:damage()
        return
    end
    self.key_idx = i
    self.picker_open = false
    self:act(nil)
end

-- Colores de una paleta por nombre (cache por canvas).
function Canvas:palette_colors(name)
    if name == nil then return nil end
    if self._pal_cache[name] ~= nil then
        return self._pal_cache[name] or nil
    end
    local ok_t, th = pcall(require, "lib.theme")
    if not ok_t or not th.PALETTE_DIR then
        self._pal_cache[name] = false
        return nil
    end
    local chunk = loadfile(th.PALETTE_DIR .. "/" .. name .. ".lua")
    if not chunk then self._pal_cache[name] = false; return nil end
    local ok_p, p = pcall(chunk)
    if not ok_p or not p or not p.colors then
        self._pal_cache[name] = false
        return nil
    end
    self._pal_cache[name] = p.colors
    return p.colors
end

function Canvas:palette_names()
    if self._palette_names then return self._palette_names end
    local ok_t, th = pcall(require, "lib.theme")
    local names = {}
    if ok_t and th.list_palettes then
        local ok_p, list = pcall(th.list_palettes)
        if ok_p and type(list) == "table" then names = list end
    end
    self._palette_names = names
    return names
end

local SWATCH_KEYS = { "bg", "bg_card", "accent", "fg", "urgent" }

function Canvas:draw(cr)
    local T = self.theme
    local bg = T.bg_rgb or { 0.08, 0.08, 0.08 }
    local card = T.bg_card_rgb or { 0.16, 0.16, 0.16 }
    local accent = T.accent_rgb or { 0.85, 0.65, 0.2 }
    local fg = T.fg_rgb or { 0.85, 0.85, 0.85 }
    local muted = T.muted_rgb or { 0.55, 0.55, 0.55 }
    local ww, hh = self:getWidth(), self:getHeight()

    cairo.set_rgb(cr, bg[1], bg[2], bg[3])
    cairo.rectangle(cr, self.x0, self.y0, ww, hh)
    cairo.fill(cr)

    -- Panel lateral de secciones.
    cairo.set_rgb(cr, card[1], card[2], card[3])
    cairo.rectangle(cr, self.x0, self.y0, SEC_W, hh)
    cairo.fill(cr)
    for i, sec in ipairs(self.sections) do
        local y = self.y0 + 12 + (i - 1) * ROW_H
        if i == self.sec_idx then
            cairo.set_rgb(cr, accent[1], accent[2], accent[3])
            cairo.rectangle(cr, self.x0, y - 4, SEC_W - 8, ROW_H - 4)
            cairo.fill(cr)
        end
        cairo.set_rgb(cr,
            i == self.sec_idx and bg[1] or fg[1],
            i == self.sec_idx and bg[2] or fg[2],
            i == self.sec_idx and bg[3] or fg[3])
        pango.draw_text(cr, self.x0 + 12, y, sec)
    end

    -- Filas de claves de la sección.
    local ks = self:keys()
    local cur = config.get()
    local x = self.x0 + SEC_W + 16
    for i, k in ipairs(ks) do
        local y = self.y0 + 12 + (i - 1) * ROW_H
        if i == self.key_idx then
            cairo.set_rgb(cr, card[1], card[2], card[3])
            cairo.rectangle(cr, x - 8, y - 4, ww - SEC_W - 40, ROW_H - 4)
            cairo.fill(cr)
            cairo.set_rgb(cr, accent[1], accent[2], accent[3])
            cairo.rectangle(cr, x - 8, y - 4, 3, ROW_H - 4)
            cairo.fill(cr)
        end
        cairo.set_rgb(cr, fg[1], fg[2], fg[3])
        pango.draw_text(cr, x, y, k.path)
        local value = cur
        for seg in k.path:gmatch("[^%.]+") do value = value and value[seg] end
        cairo.set_rgb(cr,
            k.read_only and muted[1] or accent[1],
            k.read_only and muted[2] or accent[2],
            k.read_only and muted[3] or accent[3])
        pango.draw_text(cr, x + 300, y,
            model.fmt(value) .. (k.read_only and "  (solo lectura)" or ""))
        if k.path == "theme.palette" then
            local cols = self:palette_colors(value)
            if cols then
                local sx = x + 420
                for _, key in ipairs(SWATCH_KEYS) do
                    local hex = cols[key]
                    if hex then
                        local r, g, b = G.hex_to_rgba(hex)
                        cairo.set_rgb(cr, r, g, b)
                        cairo.rectangle(cr, sx, y + 2, 18, ROW_H - 10)
                        cairo.fill(cr)
                    end
                    sx = sx + 20
                end
            end
        end
    end

    -- Catálogo de paletas (picker inline) bajo las claves.
    if self.picker_open then
        local cur = config.get()
        local active = cur.theme and cur.theme.palette
        local names = self:palette_names()
        local ky = self.y0 + 12 + #ks * ROW_H
        for j, name in ipairs(names) do
            local y = ky + (j - 1) * ROW_H
            if y + ROW_H > self.y0 + hh - 28 then break end
            local sel = (name == active)
            if sel then
                cairo.set_rgb(cr, card[1], card[2], card[3])
                cairo.rectangle(cr, x - 8, y - 4, ww - SEC_W - 40, ROW_H - 4)
                cairo.fill(cr)
                cairo.set_rgb(cr, accent[1], accent[2], accent[3])
                cairo.rectangle(cr, x - 8, y - 4, 3, ROW_H - 4)
                cairo.fill(cr)
            end
            local cols = self:palette_colors(name)
            if cols then
                local sx = x
                for _, key in ipairs(SWATCH_KEYS) do
                    local hex = cols[key]
                    if hex then
                        local r, g, b = G.hex_to_rgba(hex)
                        cairo.set_rgb(cr, r, g, b)
                        cairo.rectangle(cr, sx, y, 18, ROW_H - 8)
                        cairo.fill(cr)
                    end
                    sx = sx + 20
                end
            end
            cairo.set_rgb(cr,
                sel and accent[1] or fg[1],
                sel and accent[2] or fg[2],
                sel and accent[3] or fg[3])
            pango.draw_text(cr, x + 120, y, name)
        end
    end

    -- Pie: feedback y ayuda.
    local fy = self.y0 + hh - 24
    cairo.set_rgb(cr, muted[1], muted[2], muted[3])
    pango.draw_text(cr, self.x0 + 12, fy,
        "Up/Down: clave · Left/Right: número · Enter: toggle/ciclar · Backspace: borrar texto")
    if self.flash then
        cairo.set_rgb(cr, accent[1], accent[2], accent[3])
        pango.draw_text(cr, self.x0 + SEC_W + 16, fy, self.flash)
    end
end

local M = {}
M.Canvas = Canvas

function M.new(srv, T, opts)
    opts = opts or {}
    local canvas = Canvas.new { theme = T, schema = model.schema_from_config(config) }

    local root = W.Group.new {
        orientation = "vertical",
        padding = 10,
        children = {
            { widget = canvas, weight = 1 },
        },
    }

    root.on_key = function(_, key)
        if not key.pressed then return false end
        return canvas:on_key(key.name)
    end

    return {
        widget = root,
        stop = function() end,
        canvas = canvas,
        Canvas = Canvas,
    }
end

return M
