-- library.lua: escaneo de biblioteca de audio (FFI, sin forks).
--
-- Lista un directorio con opendir/readdir (cdef con layout glibc
-- real: d_ino de 8 bytes) y devuelve pistas de audio ordenadas por
-- nombre. Puro dato salvo el listado: specs sin X ni audio.

local ffi = require("ffi")
if not pcall(function() return ffi.C.readdir end) then
    pcall(ffi.cdef, [[
        typedef struct lane_music_dirent { unsigned long long d_ino;
            long long d_off; unsigned short d_reclen;
            unsigned char d_type; char d_name[256]; } lane_music_dirent_t;
        typedef struct lane_music_dir DIR;
        DIR *opendir(const char *name);
        lane_music_dirent_t *readdir(DIR *dirp);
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

-- Pistas de audio de un directorio: { path, title, ext } ordenadas
-- por nombre (case-insensitive). La duración la rellena el backend
-- al cargar; aquí no se lee el archivo.
function M.scan(dir)
    local tracks = {}
    for _, name in ipairs(M.list_dir(dir or ".")) do
        if fmt.is_audio(name) then
            tracks[#tracks + 1] = {
                path = (dir or ".") .. "/" .. name,
                title = name:gsub("%.%w+$", ""),
                ext = name:lower():match("%.([%w]+)$"),
            }
        end
    end
    table.sort(tracks, function(a, b)
        return a.path:lower() < b.path:lower()
    end)
    return tracks
end

return M
