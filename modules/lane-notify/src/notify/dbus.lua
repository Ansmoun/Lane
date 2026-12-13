-- dbus.lua: cliente y servidor del bus D-Bus de sesion, en Lua puro
-- sobre FFI (sockets unix del kernel). Sin libdbus ni puentes C.
--
-- Suficiente para el spec de notificaciones XDG
-- (org.freedesktop.Notifications) y para clientes de prueba:
--   - hello(), request_name(), call(), emit_signal() (cliente)
--   - dispatch() procesa lo recibido y entrega a handlers registrados
--
-- Red no bloqueante: el dueno del fd hace poll (Server:add_fd de
-- LaneTK, o el loop de test). Solo SASL y Hello son bloqueantes.
--
-- Alineacion D-Bus: relativa al inicio del MENSAJE. El cuerpo empieza
-- siempre en offset multiplo de 8, asi que alinear dentro del cuerpo
-- respecto al inicio del cuerpo equivale a alinear respecto al
-- mensaje.

local ffi = require("ffi")
local bit = require("bit")

ffi.cdef[[
    typedef unsigned int  socklen_t;
    typedef unsigned short sa_family_t;
    typedef int uid_t;
    struct sockaddr_un {
        sa_family_t sun_family;
        char        sun_path[108];
    };
    int socket(int domain, int type, int protocol);
    int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
    int fcntl(int fd, int cmd, ...);
    long read(int fd, void *buf, unsigned long count);
    long write(int fd, const void *buf, unsigned long count);
    int close(int fd);
    uid_t getuid(void);
    typedef void (*sighandler_t)(int);
    sighandler_t signal(int signum, sighandler_t handler);
]]

local SIGPIPE = 13
local SIG_IGN = ffi.cast("sighandler_t", 1)
ffi.C.signal(SIGPIPE, SIG_IGN)

local AF_UNIX = 1
local SOCK_STREAM = 1
local O_NONBLOCK = 0x800
local F_GETFL = 3
local F_SETFL = 4

local M = {}

local function log_err(s) io.stderr:write(s .. "\n") end

-- ── direccion del bus ───────────────────────────────────────────

function M.session_bus_path()
    local addr = os.getenv("DBUS_SESSION_BUS_ADDRESS")
    if not addr or addr == "" then return nil, "DBUS_SESSION_BUS_ADDRESS no definida" end
    local path = addr:match("unix:path=([^,]+)")
    if not path then return nil, "no hay unix:path en la direccion: " .. addr end
    return path
end

-- ── firmas ──────────────────────────────────────────────────────
-- Tipos: y BYTE, b BOOLEAN, n INT16, q UINT16, i INT32, u UINT32,
--        x INT64, t UINT64, d DOUBLE, s STRING, o OBJECT_PATH,
--        g SIGNATURE, a ARRAY, v VARIANT, ( STRUCT, { DICT_ENTRY

local ALIGN = {
    y = 1, b = 4, n = 2, q = 2, i = 4, u = 4,
    x = 8, t = 8, d = 8, s = 4, o = 4, g = 1,
}

local function type_align(sig)
    local c = sig:sub(1, 1)
    if c == "a" then return 4 end
    if c == "(" or c == "{" then return 8 end
    return ALIGN[c] or 1
end

-- Indice despues de consumir UN tipo completo desde i.
local function type_end(sig, i)
    local ch = sig:sub(i, i)
    if ch == "a" then
        return type_end(sig, i + 1)
    elseif ch == "(" or ch == "{" then
        local d = 0
        repeat
            local c = sig:sub(i, i)
            if c == "(" or c == "{" then d = d + 1
            elseif c == ")" or c == "}" then d = d - 1 end
            i = i + 1
        until d == 0
        return i
    else
        return i + 1
    end
end

-- Divide una firma completa en firmas de primer nivel.
local function split_signature(sig)
    local out = {}
    local i = 1
    while i <= #sig do
        local start = i
        i = type_end(sig, i)
        out[#out + 1] = sig:sub(start, i - 1)
    end
    return out
end

M.split_signature = split_signature
M.type_align = type_align

-- ── codificador ─────────────────────────────────────────────────

local Encoder = {}
Encoder.__index = Encoder

function Encoder.new()
    return setmetatable({ buf = {} }, Encoder)
end

function Encoder:len() return #self.buf end

-- Pad hasta el proximo multiplo de alignment (offset 0-based).
function Encoder:pad(alignment)
    local pos = self:len()
    local target = pos + ((alignment - pos % alignment) % alignment)
    for _ = pos, target - 1 do self.buf[#self.buf + 1] = 0 end
end

function Encoder:byte(v)
    self.buf[#self.buf + 1] = bit.band(v, 0xFF)
end

function Encoder:uint32(v)
    self:pad(4)
    v = bit.band(v, 0xFFFFFFFF)
    self.buf[#self.buf + 1] = bit.band(v, 0xFF)
    self.buf[#self.buf + 1] = bit.band(bit.rshift(v, 8), 0xFF)
    self.buf[#self.buf + 1] = bit.band(bit.rshift(v, 16), 0xFF)
    self.buf[#self.buf + 1] = bit.band(bit.rshift(v, 24), 0xFF)
end

function Encoder:int32(v)
    if v < 0 then v = v + 4294967296 end
    self:uint32(v)
end

function Encoder:uint16(v)
    self:pad(2)
    self.buf[#self.buf + 1] = bit.band(v, 0xFF)
    self.buf[#self.buf + 1] = bit.band(bit.rshift(v, 8), 0xFF)
end

function Encoder:int16(v)
    if v < 0 then v = v + 65536 end
    self:uint16(v)
end

function Encoder:uint64(v)
    self:pad(8)
    local hi = bit.band(math.floor(v / 2 ^ 32), 0xFFFFFFFF)
    local lo = bit.band(v % 2 ^ 32, 0xFFFFFFFF)
    for shift = 0, 24, 8 do self.buf[#self.buf + 1] = bit.band(bit.rshift(lo, shift), 0xFF) end
    for shift = 0, 24, 8 do self.buf[#self.buf + 1] = bit.band(bit.rshift(hi, shift), 0xFF) end
end

function Encoder:int64(v)
    if v < 0 then v = v + 2 ^ 64 end
    self:uint64(v)
end

function Encoder:boolean(v)
    self:uint32(v and 1 or 0)
end

function Encoder:double(v)
    self:pad(8)
    local sign = 0
    if v ~= v or v == math.huge or v == -math.huge then
        -- NaN/inf: caso degenerado, 0 valga lo que valga
        v = v ~= v and 0 or v
    end
    if v < 0 then sign = 1; v = -v end
    local biased, frac
    if v == 0 then
        biased, frac = 0, 0
    else
        local e = math.floor(math.log(v) / math.log(2))
        while 2 ^ (e + 1) <= v do e = e + 1 end
        while 2 ^ e > v do e = e - 1 end
        frac = (v / 2 ^ e - 1) * 2 ^ 52
        -- redondeo del ultimo bit si frac se sale de 52 bits
        frac = math.floor(frac + 0.5)
        if frac >= 2 ^ 52 then
            frac = 0
            e = e + 1
        end
        biased = e + 1023
    end
    local q = sign * 2 ^ 63 + biased * 2 ^ 52 + frac
    local lo = q % 2 ^ 32
    local hi = math.floor(q / 2 ^ 32)
    for shift = 0, 24, 8 do self.buf[#self.buf + 1] = bit.band(bit.rshift(lo, shift), 0xFF) end
    for shift = 0, 24, 8 do self.buf[#self.buf + 1] = bit.band(bit.rshift(hi, shift), 0xFF) end
end

function Encoder:string(s)
    s = tostring(s or "")
    self:uint32(#s)
    for i = 1, #s do self.buf[#self.buf + 1] = s:byte(i) end
    self.buf[#self.buf + 1] = 0
end

function Encoder:signature(s)
    s = tostring(s or "")
    self.buf[#self.buf + 1] = #s
    for i = 1, #s do self.buf[#self.buf + 1] = s:byte(i) end
    self.buf[#self.buf + 1] = 0
end

-- v puede ser:
--   escalares: numero/boolean/string
--   array: tabla Lua secuencial (lista de valores)
--   dict:  lista de pares { clave, valor }
--   variant: { firma_interna, valor }
--   struct: tabla secuencial de valores de campos
function Encoder:value(sig, v)
    local c = sig:sub(1, 1)
    if c == "y" then self:byte(v)
    elseif c == "b" then self:boolean(v)
    elseif c == "n" then self:int16(v)
    elseif c == "q" then self:uint16(v)
    elseif c == "i" then self:int32(v)
    elseif c == "u" then self:uint32(v)
    elseif c == "x" then self:int64(v)
    elseif c == "t" then self:uint64(v)
    elseif c == "d" then self:double(v)
    elseif c == "s" or c == "o" then self:string(v)
    elseif c == "g" then self:signature(v)
    elseif c == "a" then
        local elem_sig = sig:sub(2)
        self:pad(4)
        local len_pos = self:len() + 1
        self:uint32(0)
        local start = self:len()
        if elem_sig:sub(1, 1) == "{" then
            local entry = split_signature(elem_sig:sub(2, -2))
            for _, kv in ipairs(v) do
                self:pad(8)
                self:value(entry[1], kv[1])
                self:value(entry[2], kv[2])
            end
        else
            local ea = type_align(elem_sig)
            for _, ev in ipairs(v) do
                self:pad(ea)
                self:value(elem_sig, ev)
            end
        end
        local blen = self:len() - start
        for i = 0, 3 do
            self.buf[len_pos + i] = bit.band(bit.rshift(blen, 8 * i), 0xFF)
        end
        -- Espejo del decoder: array vacío termina alineado a su elemento.
        if #v == 0 then
            local ea2 = elem_sig:sub(1, 1) == "{"
                and 8 or type_align(elem_sig)
            self:pad(ea2)
        end
    elseif c == "v" then
        self:signature(v[1])
        self:value(v[1], v[2])
    elseif c == "(" then
        self:pad(8)
        local parts = split_signature(sig:sub(2, -2))
        for i, ps in ipairs(parts) do
            self:value(ps, v[i])
        end
    else
        error("dbus: tipo no soportado en firma: " .. tostring(sig))
    end
end

-- ── decodificador ───────────────────────────────────────────────

local Decoder = {}
Decoder.__index = Decoder

function Decoder.new(bytes)
    return setmetatable({ b = bytes, pos = 1 }, Decoder)
end

-- pos es 1-based; la alineacion cuenta desde el byte 0 del mensaje.
function Decoder:pad(alignment)
    local off = self.pos - 1
    local target = off + ((alignment - off % alignment) % alignment)
    if target > #self.b then error("dbus decode: pad fuera de rango") end
    self.pos = target + 1
end

function Decoder:byte()
    local v = self.b:byte(self.pos)
    self.pos = self.pos + 1
    return v
end

function Decoder:uint32()
    self:pad(4)
    local b0, b1, b2, b3 = self.b:byte(self.pos, self.pos + 3)
    self.pos = self.pos + 4
    local v = bit.bor(b0, bit.lshift(b1, 8), bit.lshift(b2, 16), bit.lshift(b3, 24))
    if v < 0 then v = v + 4294967296 end
    return v
end

function Decoder:int32()
    local v = self:uint32()
    if v >= 2147483648 then v = v - 4294967296 end
    return v
end

function Decoder:uint64()
    self:pad(8)
    local lo, hi = 0, 0
    for i = 0, 3 do lo = bit.bor(lo, bit.lshift(self.b:byte(self.pos + i), 8 * i)) end
    for i = 0, 3 do hi = bit.bor(hi, bit.lshift(self.b:byte(self.pos + 4 + i), 8 * i)) end
    self.pos = self.pos + 8
    return hi * 2 ^ 32 + lo
end

function Decoder:int64()
    local v = self:uint64()
    if v >= 2 ^ 63 then v = v - 2 ^ 64 end
    return v
end

function Decoder:uint16()
    self:pad(2)
    local b0, b1 = self.b:byte(self.pos, self.pos + 1)
    self.pos = self.pos + 2
    return bit.bor(b0, bit.lshift(b1, 8))
end

function Decoder:boolean()
    return self:uint32() ~= 0
end

function Decoder:double()
    self:pad(8)
    local q = 0
    for i = 7, 0, -1 do q = q * 256 + self.b:byte(self.pos + i) end
    self.pos = self.pos + 8
    local sign = 1
    if q >= 9.2233720368548e18 then sign = -1; q = q - 9.2233720368548e18 end
    local biased = math.floor(q / 2 ^ 52) % 2 ^ 11
    local frac = q % 2 ^ 52
    if biased == 0 then return sign * frac * 2 ^ (-1074) end
    return sign * (1 + frac / 2 ^ 52) * 2 ^ (biased - 1023)
end

function Decoder:string()
    local len = self:uint32()
    local s = self.b:sub(self.pos, self.pos + len - 1)
    self.pos = self.pos + len + 1
    return s
end

function Decoder:signature()
    local len = self:byte()
    local s = self.b:sub(self.pos, self.pos + len - 1)
    self.pos = self.pos + len + 1
    return s
end

function Decoder:value(sig)
    local c = sig:sub(1, 1)
    if c == "y" then return self:byte()
    elseif c == "b" then return self:boolean()
    elseif c == "n" then local v = self:uint16(); if v >= 32768 then v = v - 65536 end; return v
    elseif c == "q" then return self:uint16()
    elseif c == "i" then return self:int32()
    elseif c == "u" then return self:uint32()
    elseif c == "x" then return self:int64()
    elseif c == "t" then return self:uint64()
    elseif c == "d" then return self:double()
    elseif c == "s" or c == "o" then return self:string()
    elseif c == "g" then return self:signature()
    elseif c == "v" then
        local inner = self:signature()
        return { inner, self:value(inner) }
    elseif c == "a" then
        local len = self:uint32()
        local elem_sig = sig:sub(2)
        local end_off = self.pos - 1 + len
        local out = {}
        if elem_sig:sub(1, 1) == "{" then
            local entry = split_signature(elem_sig:sub(2, -2))
            while self.pos - 1 < end_off do
                self:pad(8)
                local k = self:value(entry[1])
                local v = self:value(entry[2])
                out[#out + 1] = { k, v }
            end
        else
            local ea = type_align(elem_sig)
            while self.pos - 1 < end_off do
                self:pad(ea)
                out[#out + 1] = self:value(elem_sig)
            end
        end
        self.pos = end_off + 1
        -- libdbus alinea el final de un array vacío con la alineación
        -- de su elemento (8 para dict entries): si no, el siguiente
        -- valor se desalinea (timeout=0 en Notify con body, issue #12).
        if len == 0 then
            local ea2 = elem_sig:sub(1, 1) == "{"
                and 8 or type_align(elem_sig)
            local off = self.pos - 1
            local target = off + ((ea2 - off % ea2) % ea2)
            if target <= #self.b then self.pos = target + 1 end
        end
        return out
    elseif c == "(" then
        self:pad(8)
        local parts = split_signature(sig:sub(2, -2))
        local out = {}
        for _, ps in ipairs(parts) do
            out[#out + 1] = self:value(ps)
        end
        return out
    end
    error("dbus decode: tipo no soportado: " .. tostring(sig))
end

M.Encoder = Encoder
M.Decoder = Decoder

-- ── mensajes ────────────────────────────────────────────────────

local MSG = { METHOD_CALL = 1, METHOD_RETURN = 2, ERROR = 3, SIGNAL = 4 }
local FIELD = { PATH = 1, INTERFACE = 2, MEMBER = 3, ERROR_NAME = 4,
                REPLY_SERIAL = 5, DESTINATION = 6, SENDER = 7,
                SIGNATURE = 8, UNIX_FDS = 9 }
M.MSG = MSG

-- msg = { type, flags, serial, path, interface, member, destination,
--         error_name, reply_serial, signature, body = {...} }
function M.marshal(msg)
    local enc = Encoder.new()
    local fields = {}
    local function fv(code, sig, val)
        if val ~= nil then fields[#fields + 1] = { code, sig, val } end
    end
    fv(FIELD.PATH, "o", msg.path)
    fv(FIELD.INTERFACE, "s", msg.interface)
    fv(FIELD.MEMBER, "s", msg.member)
    fv(FIELD.ERROR_NAME, "s", msg.error_name)
    fv(FIELD.REPLY_SERIAL, "u", msg.reply_serial)
    fv(FIELD.DESTINATION, "s", msg.destination)
    fv(FIELD.SIGNATURE, "g", msg.signature)

    enc:byte(string.byte("l"))        -- endianness little-endian
    enc:byte(msg.type or MSG.METHOD_CALL)
    enc:byte(msg.flags or 0)
    enc:byte(1)                        -- protocol version
    local body_len_pos = enc:len() + 1
    enc:uint32(0)                      -- body_len (placeholder)
    enc:uint32(msg.serial or 0)
    local fields_len_pos = enc:len() + 1
    enc:uint32(0)                      -- fields_len (placeholder)
    local fields_start = enc:len()

    for _, f in ipairs(fields) do
        enc:pad(8)
        enc:byte(f[1])
        enc:signature(f[2])
        enc:value(f[2], f[3])
    end
    local flen = enc:len() - fields_start
    for i = 0, 3 do
        enc.buf[fields_len_pos + i] = bit.band(bit.rshift(flen, 8 * i), 0xFF)
    end

    local body_bytes = {}
    if msg.signature and #msg.signature > 0 then
        local benc = Encoder.new()
        local parts = split_signature(msg.signature)
        for i, ps in ipairs(parts) do
            benc:pad(type_align(ps))
            benc:value(ps, msg.body[i])
        end
        body_bytes = benc.buf
    end
    local blen = #body_bytes
    for i = 0, 3 do
        enc.buf[body_len_pos + i] = bit.band(bit.rshift(blen, 8 * i), 0xFF)
    end
    enc:pad(8)
    for _, b in ipairs(body_bytes) do enc.buf[#enc.buf + 1] = b end

    return string.char(unpack(enc.buf))
end

function M.unmarshal(data)
    if #data < 16 then return nil, "cabecera incompleta" end
    if data:byte(1) ~= string.byte("l") then return nil, "endianness no soportada" end
    local dec = Decoder.new(data)
    dec.pos = 5
    local body_len = dec:uint32()
    local serial = dec:uint32()
    local fields_len = dec:uint32()
    local fields_end = dec.pos - 1 + fields_len

    local msg = { type = data:byte(2), flags = data:byte(3),
                  serial = serial, body_len = body_len }

    while dec.pos - 1 < fields_end do
        dec:pad(8)
        local code = dec:byte()
        local fsig = dec:signature()
        local val = dec:value(fsig)
        if code == FIELD.PATH then msg.path = val
        elseif code == FIELD.INTERFACE then msg.interface = val
        elseif code == FIELD.MEMBER then msg.member = val
        elseif code == FIELD.ERROR_NAME then msg.error_name = val
        elseif code == FIELD.REPLY_SERIAL then msg.reply_serial = val
        elseif code == FIELD.DESTINATION then msg.destination = val
        elseif code == FIELD.SENDER then msg.sender = val
        elseif code == FIELD.SIGNATURE then msg.signature = val
        end
    end
    dec.pos = fields_end + 1
    dec:pad(8)
    if body_len > 0 then
        if msg.signature then
            local parts = split_signature(msg.signature)
            local body = {}
            for _, ps in ipairs(parts) do
                dec:pad(type_align(ps))
                body[#body + 1] = dec:value(ps)
            end
            msg.body = body
        else
            dec.pos = dec.pos + body_len
        end
    end
    return msg
end

-- Tamaño total del primer mensaje en data (o nil si no está completo).
function M.message_length(data)
    if #data < 16 then return nil end
    local body_len = bit.bor(data:byte(5), bit.lshift(data:byte(6), 8),
        bit.lshift(data:byte(7), 16), bit.lshift(data:byte(8), 24))
    local fields_len = bit.bor(data:byte(13), bit.lshift(data:byte(14), 8),
        bit.lshift(data:byte(15), 16), bit.lshift(data:byte(16), 24))
    local total = 16 + fields_len
    total = total + ((8 - total % 8) % 8)
    return total + body_len
end

-- ── conexion ────────────────────────────────────────────────────

Connection = {}
Connection.__index = Connection
M.Connection = Connection

local function blocking_connect(path)
    local fd = ffi.C.socket(AF_UNIX, SOCK_STREAM, 0)
    if fd < 0 then return nil, "socket() fallo" end
    if #path >= 108 then ffi.C.close(fd); return nil, "ruta demasiado larga" end
    local addr = ffi.new("struct sockaddr_un")
    addr.sun_family = AF_UNIX
    ffi.copy(addr.sun_path, path)
    local rc = ffi.C.connect(fd, ffi.cast("struct sockaddr *", addr),
        ffi.sizeof("struct sockaddr_un"))
    if rc ~= 0 then
        local errno = ffi.errno()
        ffi.C.close(fd)
        return nil, "connect() fallo a " .. path .. " (errno=" .. errno .. ")"
    end
    return fd
end

function M.connect(path)
    if not path then
        path, M._addr_err = M.session_bus_path()
        if not path then return nil, M._addr_err end
    end

    local fd, cerr = blocking_connect(path)
    if not fd then return nil, cerr end

    -- SASL en modo bloqueante (el socket aún no es nonblocking).
    local uid = tostring(ffi.C.getuid())
    local hex = uid:gsub(".", function(c) return string.format("%02x", c:byte()) end)
    local function write_all(data)
        local buf = ffi.new("uint8_t[?]", #data + 1)
        ffi.copy(buf, data)
        local off = 0
        while off < #data do
            local n = ffi.C.write(fd, buf + off, #data - off)
            if n < 0 then error("dbus: write fallo durante SASL") end
            off = off + n
        end
    end
    local buf = ffi.new("uint8_t[4096]")
    local function read_line()
        local acc = ""
        while true do
            local n = ffi.C.read(fd, buf, 4095)
            if n <= 0 then error("dbus: bus cerro durante SASL") end
            acc = acc .. ffi.string(buf, n)
            local line, rest = acc:match("^([^\r\n]*)\r\n(.*)$")
            if line then return line, rest end
        end
    end

    local ok, emsg = pcall(function()
        write_all("\0AUTH EXTERNAL " .. hex .. "\r\n")
        local line = read_line()
        if not line:find("^OK") then error("AUTH rechazado: " .. line) end
        write_all("BEGIN\r\n")
    end)
    if not ok then
        ffi.C.close(fd)
        return nil, tostring(emsg)
    end

    local self = setmetatable({
        fd = fd,
        path = path,
        inbuf = "",
        serial = 0,
        unique_name = nil,
        pending = {},
        handlers = {},
        _closed = false,
    }, Connection)

    -- Pasar a no bloqueante para el loop del daemon/cliente.
    -- OJO: en varargs de FFI hay que pasar valores enteros con cast
    -- explicito; un Lua number suelto llega como double y fcntl falla
    -- en silencio (bug vivido 2026-12-13).
    local fl = ffi.C.fcntl(fd, ffi.cast("int", F_GETFL))
    ffi.C.fcntl(fd, ffi.cast("int", F_SETFL),
        ffi.cast("int", bit.bor(fl, O_NONBLOCK)))

    -- Hello obligatorio antes de cualquier otra cosa.
    local hello_ok, herr = pcall(function()
        local serial = self:_next_serial()
        self:_blocking_write(M.marshal({
            type = MSG.METHOD_CALL,
            serial = serial,
            path = "/org/freedesktop/DBus",
            destination = "org.freedesktop.DBus",
            interface = "org.freedesktop.DBus",
            member = "Hello",
        }))
        local done = false
        self.pending[serial] = function(reply)
            self.unique_name = reply.body and reply.body[1] or nil
            done = true
        end
        local deadline = os.clock() + 5
        while not done do
            local got = self:_read_once()
            if self._closed then error("bus cerro la conexion en Hello") end
            if not got and os.clock() > deadline then
                error("timeout esperando Hello")
            end
        end
    end)
    if not hello_ok then
        self:close()
        return nil, tostring(herr)
    end
    return self
end

function Connection:_next_serial()
    self.serial = self.serial + 1
    return self.serial
end

function Connection:_blocking_write(data)
    local buf = ffi.new("uint8_t[?]", #data + 1)
    ffi.copy(buf, data)
    local off = 0
    while off < #data do
        local n = ffi.C.write(self.fd, buf + off, #data - off)
        if n < 0 then error("dbus: write fallo en socket del bus") end
        off = off + n
    end
end

function Connection:_read_once()
    local buf = ffi.new("uint8_t[65536]")
    local n = ffi.C.read(self.fd, buf, 65536)
    if n > 0 then
        self.inbuf = self.inbuf .. ffi.string(buf, n)
        self:_process_buffer()
        return true
    elseif n == 0 then
        self._closed = true
        return false
    end
    return false
end

function Connection:_process_buffer()
    while true do
        local total = M.message_length(self.inbuf)
        if not total or #self.inbuf < total then return end
        local raw = self.inbuf:sub(1, total)
        self.inbuf = self.inbuf:sub(total + 1)
        local msg, err = M.unmarshal(raw)
        if not msg then
            log_err("lane-notify/dbus: mensaje corrupto descartado: " .. tostring(err))
        else
            self:_dispatch(msg)
        end
    end
end

function Connection:_dispatch(msg)
    if msg.reply_serial and self.pending[msg.reply_serial] then
        local cb = self.pending[msg.reply_serial]
        self.pending[msg.reply_serial] = nil
        pcall(cb, msg)
    end
    local h = msg.interface and self.handlers[msg.interface]
    if h then pcall(h, msg) end
end

-- Llamada bloqueante (clientes de prueba y arranque del daemon).
function Connection:call(opts, timeout_ms)
    local serial = self:_next_serial()
    self:_blocking_write(M.marshal({
        type = MSG.METHOD_CALL,
        serial = serial,
        path = opts.path,
        destination = opts.destination,
        interface = opts.interface,
        member = opts.member,
        signature = opts.signature,
        body = opts.body,
    }))
    local result
    local done = false
    self.pending[serial] = function(reply)
        result = reply
        done = true
    end
    local deadline = os.clock() + (timeout_ms or 5000) / 1000
    while not done do
        if self._closed then return nil, "bus cerro la conexion" end
        if os.clock() > deadline then
            self.pending[serial] = nil
            return nil, "timeout esperando respuesta"
        end
        self:_read_once()
    end
    if result.type == MSG.ERROR then
        return nil, result.error_name .. ": "
            .. tostring(result.body and result.body[1] or "")
    end
    return result
end

-- Handler para method calls y señales de una interface.
function Connection:on(interface, fn)
    self.handlers[interface] = fn
end

function Connection:send(msg)
    msg.serial = self:_next_serial()
    self:_blocking_write(M.marshal(msg))
    return msg.serial
end

function Connection:reply(req, signature, body)
    self:send({
        type = MSG.METHOD_RETURN,
        reply_serial = req.serial,
        destination = req.sender,
        signature = signature or "",
        body = body or {},
    })
end

function Connection:reply_error(req, error_name, text)
    self:send({
        type = MSG.ERROR,
        reply_serial = req.serial,
        destination = req.sender,
        error_name = error_name,
        signature = "s",
        body = { text or "" },
    })
end

function Connection:emit_signal(path, interface, member, signature, body)
    self:send({
        type = MSG.SIGNAL,
        path = path,
        interface = interface,
        member = member,
        signature = signature or "",
        body = body or {},
    })
end

function Connection:request_name(name, flags)
    local r = self:call({
        path = "/org/freedesktop/DBus",
        destination = "org.freedesktop.DBus",
        interface = "org.freedesktop.DBus",
        member = "RequestName",
        signature = "su",
        body = { name, flags or 4 },
    })
    if not r then return false, "request_name sin respuesta" end
    local code = r.body and r.body[1] or 0
    return code == 1, code
end

function Connection:dispatch()
    return self:_read_once()
end

function Connection:close()
    if self.fd and self.fd >= 0 then
        ffi.C.close(self.fd)
        self.fd = -1
    end
    self._closed = true
end

function Connection:is_closed() return self._closed end

return M
