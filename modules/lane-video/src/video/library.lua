-- library.lua: escaneo de directorio de videos (FFI, sin forks).
--
-- Mismo patrón que lane-music library.lua: opendir/readdir con cdef
-- de layout glibc real (d_ino de 8 bytes) y filtro por extensión de
-- video (src.media.format). Devuelve pistas ordenadas por nombre.

local ffi = require("ffi")
if not pcall(function() return ffi.C.readdir end) then
    pcall(ffi.cdef, [[
        typedef struct lane_video_dirent { unsigned long long d_ino;
            long long d_off; unsigned short d_reclen;
            unsigned char d_type; char d_name[256]; } lane_video_dirent_t;
        typedef struct lane_video_dir DIR;
        DIR *opendir(const char *name);
        lane_video_dirent_t *readdir(DIR *dirp);
        int closedir(DIR *dirp);
    ]])
end

local fmt = require("src.media.format")

local M = {}

function M.list_dir(dir)
    local out = {}
    local d = ffi.C.opendir(dir)
    if d == nil then return out end
    while true do
        local e = ffi.C.readdir(d)
        if e == nil then break end
        local name = ffi.string(e.d_name)
        if name ~= "." and name ~= ".." then out[#out + 1] = name end
    end
    ffi.C.closedir(d)
    return out
end

-- Videos de un directorio: { path, title, ext } ordenados por nombre
-- (case-insensitive). La duración la rellena el backend al cargar.
function M.scan(dir)
    local out = {}
    for _, name in ipairs(M.list_dir(dir)) do
        if fmt.is_video(name) then
            local ext = name:lower():match("%.([%w]+)$")
            out[#out + 1] = {
                path = dir .. "/" .. name,
                title = (name:gsub("%. [%w]+$", ""):gsub("%.%w+$", "")),
                ext = ext,
            }
        end
    end
    table.sort(out, function(a, b)
        return a.path:lower() < b.path:lower()
    end)
    return out
end

return M
