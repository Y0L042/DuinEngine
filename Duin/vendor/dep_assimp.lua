local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "ASSIMP",
    folder  = "assimp",
    after   = {},
    -- The lib name carries the MSVC toolset (vc145 today), so match any.
    outputs = {
        "assimp/build_vs2026/lib/" .. Cfg.build_config .. "/assimp-vc*-mt.lib",
        "assimp/build_vs2026/contrib/zlib/" .. Cfg.build_config .. "/zlibstatic*.lib",
    },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/assimp/assimp", ref = "tags/v6.0.5" } then
        return false
    end
    utils.deleteFolder(dep.folder .. "/build_vs2026")
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build_vs2026",
        defs  = {
            "BUILD_SHARED_LIBS=OFF",
            "ASSIMP_BUILD_TESTS=OFF",
            "ASSIMP_BUILD_SAMPLES=OFF",
            "ASSIMP_BUILD_ASSIMP_TOOLS=OFF",
            "ASSIMP_INSTALL=OFF",
            "ASSIMP_WARNINGS_AS_ERRORS=OFF",
            "ASSIMP_INJECT_DEBUG_POSTFIX=OFF",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build_vs2026" }
end

return dep
