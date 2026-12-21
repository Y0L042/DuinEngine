local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "SDL3",
    folder  = "sdl",
    after   = {},
    outputs = { "sdl/build/" .. Cfg.build_config .. "/SDL3-static.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/libsdl-org/SDL", ref = "tags/release-3.4.0" } then
        return false
    end
    return utils.cmakeConfigure{
        src   = dep.folder,
        build = dep.folder .. "/build",
        defs  = {
            "SDL_SHARED=OFF",
            "SDL_STATIC=ON",
            "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug,
        },
    } and utils.cmakeBuild{ build = dep.folder .. "/build" }
end

return dep
