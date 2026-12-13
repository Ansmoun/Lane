-- widgets_config.lua: resolución de la lista de widgets por lado.
--
-- Prioridad: config.bar.widgets > tema. Puro dato (sin LaneTK): el
-- criterio B5 es que añadir o quitar un widget de la barra solo
-- requiera tocar ~/.config/lane/config.lua:
--
--   bar = { widgets = { right = { "clock", "vol" }, left = {} } }
--
-- Un lado definido (tabla) REEMPLAZA la lista del tema; los lados no
-- definidos conservan la del tema. Entradas: strings (nombre de widget
-- registrado) o tablas toggle_group, igual que en los temas.

local M = {}

M.SIDES = { "left", "center", "right" }

local function copy_list(list)
    local out = {}
    for i, e in ipairs(list) do out[i] = e end
    return out
end

-- Devuelve un spec NUEVO con los lados de user aplicados sobre base.
-- base no se muta. user nil / no tabla / sin lados válidos => base.
function M.apply(base, user)
    if type(user) ~= "table" then return base end
    local changed = false
    local sides = {}
    for _, side in ipairs(M.SIDES) do
        local wl = user[side]
        if type(wl) == "table" then
            sides[side] = copy_list(wl)
            changed = true
        end
    end
    if not changed then return base end
    local out = {}
    for k, v in pairs(base or {}) do out[k] = v end
    for side, wl in pairs(sides) do out[side] = wl end
    return out
end

return M
