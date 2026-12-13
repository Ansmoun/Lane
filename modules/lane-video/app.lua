-- app.lua: reproductor de video de Lane (frontal video de lane-media).
--
--   ./run app.lua <directorio> [--duration-ms=N] [--backend=NOMBRE]
--
-- Backend por --backend o LANE_VIDEO_BACKEND (default "null"; el de
-- libmpv se registra cuando el COORD acuerde el de B3, issue coord- #9).

local App = require("lib.app")

local dir, duration_ms, backend, want_fs = nil, nil, nil, false
local args = {}
for _, a in ipairs(arg or {}) do
    local n
    n = a:match("^--duration%-ms=(%d+)$"); if n then duration_ms = tonumber(n) end
    n = a:match("^--backend=([%w%-]+)$"); if n then backend = n end
    if a == "--fullscreen" then want_fs = true end
    if not a:match("^%-%-") then args[#args + 1] = a end
end
dir = args[1] or "."

-- Fullscreen a nivel de app: Window del toolkit no expone resize y el
-- motor es de ALFA; aquí solo se usa la API pública de xcb
-- (configure_window X|Y|Width|Height) sobre la ventana propia.
local xcb = require("lib.xcb")
local fullscreen = false
local saved_geo = nil
local toggle_fullscreen_fn = nil
local app

local function do_toggle_fullscreen()
    local win = app and app.win
    if not win or win.destroyed then return end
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

app = App.new {
    name  = "video",
    title = "LANE \xe2\x80\x94 Video",
    width = 720, height = 520,
    build = function(srv, T)
        toggle_fullscreen_fn = do_toggle_fullscreen
        local tab = require("tab").new(srv, T, { dir = dir, backend = backend,
            toggle_fullscreen = function() toggle_fullscreen_fn() end })
        -- En build la Window aún no existe (self.win se asigna
        -- después); el toggle se aplica en el primer tick útil.
        if want_fs then srv:add_timeout(80, do_toggle_fullscreen) end
        if duration_ms then
            srv:add_timeout(duration_ms, function() srv:stop() end)
        end
        return tab
    end,
}

app:run()
