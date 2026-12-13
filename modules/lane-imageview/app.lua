-- app.lua: visor de imágenes de Lane (B2).
--
--   ./run app.lua <directorio> [--start N] [--auto-next-ms N] [--duration-ms N]
--
-- Navegación: Left/Right (carrusel), +/- zoom, 0 ajustar, r rotar,
-- arrastre para pan, rueda para zoom, Esc cierra.

local App    = require("lib.app")
local images = require("lib.images")
local xcb    = require("lib.xcb")

local dir = "."
local start, auto_next_ms, duration_ms, want_fs = nil, nil, nil, false
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--start=(%d+)$");        if n then start = tonumber(n) end
    n = a:match("^--auto%-next%-ms=(%d+)$"); if n then auto_next_ms = tonumber(n) end
    n = a:match("^--duration%-ms=(%d+)$");  if n then duration_ms = tonumber(n) end
    if a == "--fullscreen" then want_fs = true end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or "."

-- Presupuesto de la cache LRU por variable de entorno (o 48 MiB).
local budget = tonumber(os.getenv("LANE_IMAGEVIEW_BUDGET_KB"))
if budget then images.configure({ budget_bytes = budget * 1024 }) end

-- Pantalla completa: mismo mecanismo de lane-video (configure_window
-- sobre la ventana propia; la API pública de xcb, nada del motor).
local fullscreen = false
local saved_geo = nil
local toggle_fullscreen_fn = nil
local app

local function do_toggle_fullscreen()
    local win = app and app.win
    if not win or win.destroyed then
        -- la Window se asigna tras build: rearmar hasta que exista.
        if app and app.srv then
            app.srv:add_timeout(120, do_toggle_fullscreen)
        end
        return
    end
    if not fullscreen then
        local scr = xcb.get_screen(app.srv.conn, 0)
        saved_geo = { x = win.x, y = win.y, w = win.width, h = win.height }
        xcb.configure_window(app.srv.conn, win.id,
            xcb.CONFIG.X + xcb.CONFIG.Y + xcb.CONFIG.Width + xcb.CONFIG.Height,
            { x = 0, y = 0,
              width = scr.width_in_pixels, height = scr.height_in_pixels })
        xcb.flush(app.srv.conn)
        fullscreen = true
    elseif saved_geo then
        xcb.configure_window(app.srv.conn, win.id,
            xcb.CONFIG.X + xcb.CONFIG.Y + xcb.CONFIG.Width + xcb.CONFIG.Height,
            { x = saved_geo.x, y = saved_geo.y,
              width = saved_geo.w, height = saved_geo.h })
        xcb.flush(app.srv.conn)
        fullscreen = false
    end
end

local tab

app = App.new {
    name  = "imageview",
    title = "LANE \xe2\x80\x94 Visor de im\xc3\xa1genes",
    width = 960, height = 640,
    build = function(srv, T)
        toggle_fullscreen_fn = do_toggle_fullscreen
        tab = require("tab").new(srv, T, {
            dir = dir, start = start,
        })
        -- f/F11: pantalla completa (paridad con lane-video); el on_key
        -- del tab manda en sus teclas propias, lo envolvemos sin pisarlo.
        local tab_key = tab.on_key
        tab.on_key = function(key)
            if key.pressed and (key.name == "f" or key.name == "F11") then
                do_toggle_fullscreen()
                return true
            end
            return tab_key(key)
        end
        if want_fs then srv:add_timeout(80, do_toggle_fullscreen) end
        if auto_next_ms then
            tab.canvas.srv = srv
            srv:add_timer(auto_next_ms, function()
                tab.state:next()
            end)
        end
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
