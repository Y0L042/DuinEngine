local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "FLECS",
    folder  = "flecs",
    after   = {},
    outputs = { "flecs/build_vs2026/" .. Cfg.build_config .. "/flecs_static.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/SanderMertens/flecs", ref = "tags/v4.2.0" } then
        return false
    end
    utils.deleteFolder(dep.folder .. "/build_vs2026")
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build_vs2026",
        defs  = {
            "BUILD_SHARED_LIBS=OFF",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build_vs2026" }
end

return dep
