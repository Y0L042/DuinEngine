local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "REFLECTCPP",
    folder  = "reflectcpp",
    after   = {},
    outputs = { "reflectcpp/build/" .. Cfg.build_config .. "/reflectcpp.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/getml/reflect-cpp", ref = "tags/v0.22.0" } then
        return false
    end
    utils.deleteFolder(dep.folder .. "/build")
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build",
        defs  = {
            "CMAKE_CXX_STANDARD=20",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build", jobs = 4 }
end

return dep
