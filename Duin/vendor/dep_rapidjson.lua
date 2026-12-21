local utils = require "utils"
-- Header-only: fetched, not built.
local dep = {
    name    = "RAPIDJSON",
    folder  = "rapidjson",
    after   = {  },
    outputs = { "rapidjson/include/rapidjson/document.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/Tencent/rapidjson", ref = "tags/v1.1.0" }
end

return dep
