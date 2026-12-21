local utils = require "utils"
-- Fetched only: BGFX builds bimg.
local dep = {
    name    = "BIMG",
    folder  = "bimg",
    after   = { "BX" },
    outputs = { "bimg/include/bimg/bimg.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/bkaradzic/bimg", ref = "9114b47" }
end

return dep
