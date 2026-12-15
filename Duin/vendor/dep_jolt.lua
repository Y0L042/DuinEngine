local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "JOLT",
    folder  = "jolt",
    after   = {},
    outputs = { "jolt/Build/vs2026/" .. Cfg.build_config .. "/Jolt.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/jrouwe/JoltPhysics", ref = "v5.5.0", recursive = false } then
        return false
    end
    utils.deleteFolder(dep.folder .. "/Build/vs2026")
    return utils.cmakeConfigure{
        src   = dep.folder .. "/Build",
        build = dep.folder .. "/Build/vs2026",
        defs  = {
            "USE_STATIC_MSVC_RUNTIME_LIBRARY=" .. ((Cfg.CRT == "MT") and "ON" or "OFF"),
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
            'CMAKE_CXX_FLAGS="/DJPH_ENABLE_ASSERTS"',
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/Build/vs2026" }
end

return dep
