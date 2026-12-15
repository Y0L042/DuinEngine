local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "TRACY",
    folder  = "tracy",
    after   = {},
    outputs = { "tracy/build_vs2026/" .. Cfg.build_config .. "/TracyClient.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/wolfpld/tracy.git", ref = "tags/v0.13.1" } then
        return false
    end
    utils.deleteFolder(dep.folder .. "/build_vs2026")
    local crt_flag = (Cfg.CRT == "MT") and "/MTd" or "/MDd"
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build_vs2026",
        defs  = {
            "TRACY_ENABLE=ON",
            "TRACY_ON_DEMAND=ON",
            "BUILD_SHARED_LIBS=OFF",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
            'CMAKE_C_FLAGS_DEBUG="' .. crt_flag .. '"',
            'CMAKE_CXX_FLAGS_DEBUG="' .. crt_flag .. '"',
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build_vs2026" }
end

return dep
