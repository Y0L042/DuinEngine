local utils = require "utils"
-- Follows the default branch. Fetched only.
local dep = {
    name    = "TOMLDASLANG",
    folder  = "toml-daslang",
    after   = { "DASLANG" },
    outputs = { "toml-daslang/src/tomlc17.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/Y0L042/tomlc17-daslang.git" }
end

return dep
