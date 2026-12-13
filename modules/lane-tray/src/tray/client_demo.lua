-- client_demo.lua: cliente XEmbed de prueba para lane-tray.
--
-- Simula lo que hace un icono real (nm-applet): crea una ventana,
-- publica _XEMBED_INFO, pide dock al manager del systray y se deja
-- embeber. Imprime eventos en stdout para la evidencia:
--   TRAY-EMBEDDED  reparent recibido
--   TRAY-CLICK     button press sobre el icono
--   TRAY-QUIT      enviado al manager (fin de prueba)
--
-- Uso: luajit src/tray/client_demo.lua [--quit-after-ms N]

local ffi = require("ffi")
local bit = require("bit")
local xcb = require("lib.xcb")
local extra = require("src.tray.xcb_extra")

local quit_after_ms = 4000
local self_click_ms = nil
for _, a in ipairs(arg or {}) do
    local n = a:match("^--quit%-after%-ms=(%d+)$")
    if n then quit_after_ms = tonumber(n) end
    n = a:match("^--self%-click%-ms=(%d+)$")
    if n then self_click_ms = tonumber(n) end
end

local conn = xcb.connect(nil)
local screen = xcb.get_screen(conn, 0)

local atom_xembed_info = xcb.intern_atom(conn, "_XEMBED_INFO", false)
local atom_opcode = xcb.intern_atom(conn, "_NET_SYSTEM_TRAY_OPCODE", false)
local atom_quit = xcb.intern_atom(conn, "_LANE_TRAY_QUIT", false)

-- Ventana del icono (top-level normal hasta ser embebida).
local wid, err = xcb.create_window(conn, {
    parent = screen.root,
    x = -100, y = -100,
    width = 22, height = 22,
    background_pixel = 0x2ecc40,
    event_mask = bit.bor(
        xcb.EVENT_MASK.StructureNotify,
        xcb.EVENT_MASK.ButtonPress),
})
if not wid then error("no se crea la ventana: " .. tostring(err)) end

-- _XEMBED_INFO: [version, flags] con XEMBED_MAPPED.
local version_flags = ffi.new("uint32_t[2]", { 0, 1 })
xcb.change_property(conn, wid, atom_xembed_info, atom_xembed_info,
    32, 2, version_flags)
xcb.map_window(conn, wid)
xcb.flush(conn)

-- Pedir dock al manager dueño de _NET_SYSTEM_TRAY_S0.
local selection = xcb.intern_atom(conn, "_NET_SYSTEM_TRAY_S0", false)
local manager = extra.get_selection_owner_sync(conn, selection)
if manager == 0 then
    io.stderr:write("client_demo: no hay manager de systray\n")
    os.exit(1)
end
xcb.send_event(conn, manager, 0, {
    window = manager,
    type = atom_opcode,
    format = 32,
    data = { 0, 0, wid, 0, 0 },  -- [timestamp, REQUEST_DOCK, wid]
})
xcb.flush(conn)

local embedded = false
local clicked = false
local t0 = xcb.now_ms()

while true do
    local ev = extra.wait_event(xcb, conn)
    if ev == nil then break end
    ffi.C.free(ev)
    local t = bit.band(ev.response_type, 0x7f)
    if t == xcb.EVENT.ReparentNotify then
        embedded = true
        io.stderr:write("TRAY-EMBEDDED\n")
    elseif t == xcb.EVENT.ButtonPress then
        clicked = true
        io.stderr:write("TRAY-CLICK\n")
        -- Fin de prueba: avisar al manager y salir.
        xcb.send_event(conn, manager, 0, {
            window = manager,
            type = atom_quit,
            format = 32,
            data = { 0, 0, 0, 0, 0 },
        })
        xcb.flush(conn)
        break
    elseif t == xcb.EVENT.DestroyNotify then
        break
    end
    -- Click automatizado: un ButtonPress sintético a la propia ventana
    -- embebida (mismo evento y ventana que un click real; XTEST queda
    -- fuera de las pruebas automatizadas).
    if embedded and self_click_ms and not clicked
        and xcb.now_ms() - t0 > self_click_ms then
        local btn = ffi.new("xcb_button_press_event_t")
        btn.response_type = xcb.EVENT.ButtonPress
        btn.detail = 1
        btn.event = wid
        btn.window = wid
        btn.same_screen = 1
        xcb.send_event(conn, wid, 0,
            ffi.cast("const char*", btn))
        xcb.flush(conn)
        self_click_ms = nil
    end
    if not clicked and xcb.now_ms() - t0 > quit_after_ms then
        io.stderr:write("TRAY-TIMEOUT embedded=" .. tostring(embedded) .. "\n")
        break
    end
end

xcb.destroy_window(conn, wid)
xcb.flush(conn)
xcb.disconnect(conn)
