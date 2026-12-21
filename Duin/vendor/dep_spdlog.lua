local utils = require "utils"
-- Header-only: fetched, not built.
local dep = {
    name    = "SPDLOG",
    folder  = "spdlog",
    after   = {  },
    outputs = { "spdlog/include/spdlog/spdlog.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/gabime/spdlog", ref = "tags/v1.15.0" }
end

return dep
