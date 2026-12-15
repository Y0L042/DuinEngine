local utils = require "utils"
-- Header-only: fetched, not built.
local dep = {
    name    = "FMT",
    folder  = "fmt",
    after   = {  },
    outputs = { "fmt/include/fmt/format.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/fmtlib/fmt", ref = "tags/11.0.2" }
end

return dep
