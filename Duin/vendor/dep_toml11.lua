local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "TOML11",
    folder  = "toml11",
    after   = {},
    outputs = { "toml11/build/src/" .. Cfg.build_config .. "/toml11.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/ToruNiina/toml11", ref = "v4.4.0" } then
        return false
    end
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build",
        defs  = {
            "TOML11_PRECOMPILE=ON",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build" }
end

return dep
