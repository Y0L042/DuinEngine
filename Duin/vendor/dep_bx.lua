local utils = require "utils"
-- Fetched only: BGFX builds bx (and uses bx's genie to generate its projects).
local dep = {
    name    = "BX",
    folder  = "bx",
    after   = {  },
    outputs = { "bx/include/bx/bx.h", "bx/tools/bin/windows/genie.exe" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/bkaradzic/bx", ref = "cac72f6" }
end

return dep
