local App = require("lib.app")

App.new {
    name  = "sysmon",
    title = "LANE \xe2\x80\x94 Monitor de recursos",
    width = 900, height = 560,
    build = function(srv, T)
        return require("tab").new(srv, T)
    end,
}:run()
