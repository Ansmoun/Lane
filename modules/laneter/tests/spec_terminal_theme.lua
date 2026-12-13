-- tests/spec_terminal_theme.lua — specs del recoloreado en caliente
-- del terminal de laneter (Terminal:apply_theme).
--
-- libvterm no existe en el sandbox de CI, asi que pty y vterm van
-- con stubs: solo se ejercita la logica de colores del widget, que
-- es lo que hot-reload de theme.palette necesita.
--
-- Uso: ./run tests/spec_terminal_theme.lua

local passed, failed = 0, 0
local function spec(name, fn)
    local ok, err = pcall(fn)
    if ok then passed = passed + 1
    else failed = failed + 1; io.stderr:write("FALLA: " .. name .. ": " .. tostring(err) .. "\n") end
end
local function eq(a, b, ctx)
    if a ~= b then error(("esperado %s, obtenido %s (%s)")
        :format(tostring(b), tostring(a), ctx or "")) end
end

-- ── stubs (módulos con FFI) ─────────────────────────────────────

package.preload["lib.cairo"] = function()
    local C = {}
    function C.set_rgb() end
    function C.set_rgba() end
    function C.rectangle() end
    function C.fill() end
    function C.paint() end
    function C.stroke() end
    function C.set_line_width() end
    return C
end

local invalidated = 0
package.preload["lib.terminal.render"] = function()
    local R = {}
    function R.new(font)
        return { invalidate_snapshot = function() invalidated = invalidated + 1 end }
    end
    return R
end

package.preload["lib.terminal.pty"] = function()
    local P = {}
    function P.spawn(shell, cols, rows) return { fd = 42, pid = 1234 } end
    function P.read(fd, n) return nil end
    function P.write(fd, bytes) return true end
    return P
end

package.preload["lib.terminal.vterm"] = function()
    local V = {}
    function V.new(cols, rows)
        return {
            feed = function() end,
            set_size = function() end,
            PROP_MOUSE = 1,
            set_scrollback_callbacks = function() end,
        }
    end
    return V
end

local Terminal = require("lib.terminal.widget")

local function make_term(T)
    local w = { add_damage = function() end, damage_all_calls = 0 }
    function w:damage_all() self.damage_all_calls = self.damage_all_calls + 1 end
    local term = Terminal.new { theme = T, shell = "/bin/sh" }
    term.window = w
    return term, w
end

-- ── specs ───────────────────────────────────────────────────────

spec("new: colores por defecto desde tokens del tema", function()
    local T = { fg_rgb = { 0.92, 0.86, 0.83 }, bg_rgb = { 0.113, 0.125, 0.129 } }
    local term = Terminal.new { theme = T, shell = "/bin/sh" }
    -- El widget no redondea: deja el float para cairo.
    eq(math.floor(term.default_fg[1] + 0.5), 235, "fg r")
    eq(math.floor(term.default_fg[2] + 0.5), 219, "fg g")
    eq(math.floor(term.default_fg[3] + 0.5), 212, "fg b")
    eq(math.floor(term.default_bg[1] + 0.5), 29, "bg r")
    eq(math.floor(term.default_bg[2] + 0.5), 32, "bg g")
    eq(math.floor(term.default_bg[3] + 0.5), 33, "bg b")
end)

spec("apply_theme: recolorea tras mutar la tabla del tema", function()
    local T = { fg_rgb = { 0.9, 0.9, 0.9 }, bg_rgb = { 0.1, 0.1, 0.13 } }
    local term, w = make_term(T)
    invalidated = 0
    -- Simula theme.reload_in_place: muta en el lugar.
    T.bg_rgb = { 40 / 255, 42 / 255, 54 / 255 }
    T.fg_rgb = { 0.97, 0.97, 0.97 }
    eq(term:apply_theme(), true)
    eq(math.floor(term.default_bg[1] + 0.5), 40, "bg r nuevo")
    eq(math.floor(term.default_bg[2] + 0.5), 42, "bg g nuevo")
    eq(math.floor(term.default_bg[3] + 0.5), 54, "bg b nuevo")
    eq(math.floor(term.default_fg[1] + 0.5), 247, "fg nuevo")
    eq(invalidated, 1, "snapshot invalidado")
    eq(w.damage_all_calls, 1, "damage de ventana")
end)

spec("apply_theme: sin tema usa los defaults hardcodeados", function()
    local term = Terminal.new { shell = "/bin/sh" }
    term._theme = nil
    term.window = nil
    eq(term:apply_theme(), true)
    eq(term.default_fg[1], 220, "DEFAULT_FG")
    eq(term.default_bg[1], 20, "DEFAULT_BG")
end)

spec("apply_theme: sin ventana no explota y sí recolorea", function()
    local T = { fg_rgb = { 0.9, 0.9, 0.9 }, bg_rgb = { 0.1, 0.1, 0.13 } }
    local term = Terminal.new { theme = T, shell = "/bin/sh" }
    term.window = nil
    T.bg_rgb = { 0.16, 0.16, 0.21 }
    eq(term:apply_theme(), true)
    eq(math.floor(term.default_bg[1] + 0.5), 41, "recoloreado sin ventana")
end)

print(("spec_terminal_theme: %d ok, %d fallan"):format(passed, failed))
if failed > 0 then os.exit(1) end
