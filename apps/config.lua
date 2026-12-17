-- Configuración de LANE: apariencia, entorno, atajos.
-- watch_theme = true para que reload_in_place local dispare el
-- rebuild del arbol (config aplica cambios de paleta en si mismo).
--
-- DEPRECATED: esta app vieja (tabs, sección Animaciones) convive con
-- modules/lane-control y confunde (pendiente A8 del cuartel). El
-- reemplazo oficial es lane-control, con entrada propia en el
-- launcher (.desktop lane-control). No agregar funcionalidad acá.

local App = require("lib.app")

App.new {
    name  = "config",
    title = "LANE — Configuración",
    width = 700, height = 620,
    watch_theme = true,
    build = function(srv, T)
        return require("tabs.config").new(srv, T)
    end,
}:run()
