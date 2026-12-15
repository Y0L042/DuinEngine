local utils = require "utils"
-- Header-only: fetched, not built.
local dep = {
    name    = "DOCTEST",
    folder  = "doctest",
    after   = {  },
    outputs = { "doctest/doctest/doctest.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/doctest/doctest", ref = "tags/v2.4.12" }
end

return dep
