local App = require("lib.app")

App.new {
    name  = "battery",
    title = "LANE \xe2\x80\x94 Bater\xc3\xada",
    width = 500, height = 560,
    build = function(srv, T)
        return require("tab").new(srv, T)
    end,
}:run()
