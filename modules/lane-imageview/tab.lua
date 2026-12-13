-- tab.lua: tab del visor — lienzo principal + tira de miniaturas.
--
-- La tira reutiliza el widget Gallery de LaneTK (construir sobre lo
-- existente). Las miniaturas se generan con lib.images (B1) a PNG en
-- el cache del usuario y Gallery las carga con load_png_cached.

local Area      = require("lib.area")
local Group     = require("lib.widgets.group")
local Gallery   = require("lib.widgets.gallery")
local Canvas    = require("src.viewer.canvas")
local state     = require("src.viewer.state")
local images    = require("lib.images")
local fs        = require("lib.fs")
local uri       = require("lib.uri")
local log       = require("lib.log")

local ffi = require("ffi")
-- dirent y mkdir: cdef propio (guardado) para no depender de otros.
if not pcall(function() return ffi.C.readdir end) then
    pcall(ffi.cdef, [[
        typedef struct lanetk_dirent { unsigned long long d_ino;
            long long d_off; unsigned short d_reclen;
            unsigned char d_type; char d_name[256]; } lanetk_dirent_t;
        typedef struct lanetk_dir DIR;
        DIR *opendir(const char *name);
        lanetk_dirent_t *readdir(DIR *dirp);
        int closedir(DIR *dirp);
        int mkdir(const char *pathname, unsigned mode);
    ]])
end

local M = {}

local EXT = { png=true, jpg=true, jpeg=true, webp=true, gif=true,
              bmp=true, svg=true, xpm=true, tiff=true, tif=true, avif=true }

local function listdir(dir)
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

local function mkdir_p(path)
    local cur = ""
    for seg in path:gmatch("[^/]+") do
        cur = cur .. "/" .. seg
        ffi.C.mkdir(cur, 0x1ED)  -- 0755; EEXIST es inofensivo
    end
end

local function list_images(dir)
    local out = {}
    local entries = listdir(dir)
    table.sort(entries)
    for _, name in ipairs(entries) do
        local ext = name:lower():match("%.([%w]+)$")
        if ext and EXT[ext] then
            local full = dir .. "/" .. name
            if fs.is_file(full) then out[#out + 1] = full end
        end
    end
    return out
end

local function thumb_path(src)
    local base = (os.getenv("XDG_CACHE_HOME") or
        (os.getenv("HOME") or "/tmp") .. "/.cache") .. "/lane-imageview"
    mkdir_p(base)
    local hash = uri.md5(src) or tostring(#src) .. "-" .. src:gsub("%W", "_")
    return base .. "/" .. hash .. ".png"
end

function M.new(srv, T, opts)
    opts = opts or {}
    local dir = opts.dir or "."
    local paths = list_images(dir)
    log.info("imageview", "%d imágenes en %s", #paths, dir)

    local st = state.new(paths, { start = opts.start })

    -- Miniaturas (una vez por tab): decodifica a 110 px y escribe PNG.
    for _, p in ipairs(paths) do
        local tp = thumb_path(p)
        if not fs.exists(tp) then
            local surf = images.surface(p, 128, 128, { lru = images.lru_new(32 * 1024 * 1024) })
            if surf then
                require("ffi").load("libcairo.so.2")
                    .cairo_surface_write_to_png(surf, tp)
            end
        end
    end

    local items = {}
    for _, p in ipairs(paths) do
        items[#items + 1] = { path = p, thumb = thumb_path(p) }
    end

    local canvas = Canvas.new {
        state = st, theme = T,
        min_height = 200,
    }

    local gallery = Gallery.new {
        theme = T, item_size = 96, gap = 6,
        items = items, selected = st:current(),
        on_select = function(path)
            for i, it in ipairs(items) do
                if it.path == path then st:set_index(i) return end
            end
        end,
    }

    -- on_change DESPUÉS de crear gallery: el callback la referencia
    -- como upvalue (si se asigna antes, era global nil).
    st.on_change = function()
        canvas:damage()
        gallery.set_selected(st:current())
        canvas:prefetch_neighbors(srv)
    end

    local strip_bg = Area.new { min_height = 0 }

    -- Layout vertical: lienzo arriba (todo el espacio), tira abajo.
    local root = Group.new {
        orientation = "vertical",
        children = {
            { widget = canvas,  weight = 1.0 },
            { widget = gallery, weight = 0.0 },
        },
    }

    -- Teclado.
    local function on_key(key)
        if not key.pressed then return false end
        local n = key.name
        if n == "Right" or n == "Next" then st:next(); return true end
        if n == "Left" or n == "Prior" then st:prev(); return true end
        if n == "Plus" or n == "KP_Add" or n == "Equal" then st:zoom_in(); canvas:damage(); return true end
        if n == "Minus" or n == "KP_Subtract" then st:zoom_out(); canvas:damage(); return true end
        if n == "0" then st:zoom_fit(); canvas:damage(); return true end
        if n == "r" or n == "R" then st:rotate(); canvas:damage(); return true end
        return false
    end

    return {
        widget = root,
        on_key = on_key,
        state = st,
        canvas = canvas,
        gallery = gallery,
    }
end

return M
