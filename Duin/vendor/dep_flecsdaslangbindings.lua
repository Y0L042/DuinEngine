local utils = require "utils"
-- DuinEngine branch: flecs_core module name, DLL build settings and flecs_boost that
-- Duin requires. main is the standalone version and does not load in Duin.
-- Fetched only: flecs_das is built as a project of the main premake workspace.
local dep = {
    name    = "FLECSDASLANGBINDINGS",
    folder  = "flecs-daslang",
    after   = { "FLECS", "DASLANG" },
    outputs = { "flecs-daslang/flecs_das/src/flecs_das.h" },
}

function dep.build()
    return utils.gitFetch{ folder = dep.folder, repo = "https://github.com/Y0L042/flecs-daslang", branch = "DuinEngine" }
end

return dep
