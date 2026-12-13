-- xcb_extra.lua: funciones xcb que LaneTK no expone vía lib.xcb.
--
-- OJO: ffi.C NO ve libxcb (ffi.load crea namespace privado), así que
-- aquí se usa el namespace de libxcb (ffi.load cachea por nombre: es
-- el MISMO objeto que usa lib.xcb). Los tipos ya están declarados por
-- bindings/cdef/xcb.lua, que debe cargarse antes (requiere lib.xcb).

local ffi = require("ffi")

-- xcb_wait_for_event NO está declarado en bindings/cdef/xcb.lua
-- (bug latente de lib.xcb.wait_event, reportado a ALFA). Aquí hay un
-- wait propio: poll sobre el fd de la conexión + poll_event.
if not pcall(require, "bindings.cdef.poll") then
    ffi.cdef[[
        typedef unsigned long nfds_t;
        struct pollfd { int fd; short events; short revents; };
        int poll(struct pollfd *fds, nfds_t nfds, int timeout_ms);
    ]]
end

pcall(ffi.cdef, [[
    xcb_void_cookie_t xcb_reparent_window(xcb_connection_t *c,
        xcb_window_t window, xcb_window_t parent,
        int16_t x, int16_t y);
    xcb_void_cookie_t xcb_change_save_set(xcb_connection_t *c,
        uint8_t mode, xcb_window_t window);
    xcb_void_cookie_t xcb_set_selection_owner(xcb_connection_t *c,
        xcb_window_t owner, xcb_atom_t selection,
        xcb_timestamp_t time);
    xcb_void_cookie_t xcb_get_selection_owner(xcb_connection_t *c,
        xcb_atom_t selection);
    typedef struct {
        uint8_t      response_type;
        uint8_t      pad0;
        uint16_t     sequence;
        uint32_t     length;
        xcb_window_t owner;
    } xcb_get_selection_owner_reply_t;
    xcb_get_selection_owner_reply_t *xcb_get_selection_owner_reply(
        xcb_connection_t *c, xcb_void_cookie_t cookie,
        xcb_generic_error_t **e);
]])

local xcb = ffi.load("xcb")

local M = {}

M.reparent_window      = xcb.xcb_reparent_window
M.change_save_set      = xcb.xcb_change_save_set
M.set_selection_owner  = xcb.xcb_set_selection_owner
M.get_selection_owner  = xcb.xcb_get_selection_owner

-- xcb_get_selection_owner es un cookie: esta es la versión que
-- devuelve el wid del dueño (0 si no hay).
function M.get_selection_owner_sync(conn, selection)
    local cookie = xcb.xcb_get_selection_owner(conn, selection)
    local reply = xcb.xcb_get_selection_owner_reply(conn, cookie, nil)
    if reply == nil then return 0 end
    local owner = reply.owner
    ffi.C.free(reply)
    return tonumber(owner)
end

local POLLIN = 1
function M.wait_event(xcb_lib, conn)
    local ev = xcb_lib.poll_event(conn)
    while ev == nil do
        local pfd = ffi.new("struct pollfd")
        pfd.fd = xcb_lib.get_file_descriptor(conn)
        pfd.events = POLLIN
        ffi.C.poll(pfd, 1, 1000)
        ev = xcb_lib.poll_event(conn)
    end
    return ev
end

return M
