local utils = require "utils"

-- Not built here: the sources are copied into Duin/src/external.
local dep = {
    name    = "IMGUI",
    folder  = "imgui",
    after   = {},
    outputs = {
        "../src/external/imgui.h",
        "../src/external/imgui.cpp",
        "../src/external/backends/imgui_impl_sdl3.cpp",
    },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/ocornut/imgui", ref = "148bd34a7e8106cd6e8dae8411a506a8e3e84f40" } then
        return false
    end

    -- Copy core ImGui source files to external/
    local ok = utils.copyFiles(dep.folder, "../src/external", {
        "imgui.cpp", "imgui.h",
        "imgui_demo.cpp", "imgui_draw.cpp",
        "imgui_internal.h", "imgui_tables.cpp", "imgui_widgets.cpp",
        "imconfig.h",
        "imstb_rectpack.h", "imstb_textedit.h", "imstb_truetype.h",
    })

    -- Copy SDL3 backend files to external/backends/
    local backendsDir = "../src/external/backends"
    ok = utils.copyFiles(dep.folder .. "/backends", backendsDir, {
        "imgui_impl_sdl3.cpp", "imgui_impl_sdl3.h",
    }) and ok

    -- Patch include paths: upstream uses "imgui.h" but we keep imgui in external/
    utils.patchFile(backendsDir .. "/imgui_impl_sdl3.h",   '"imgui%.h"',   '"../../external/imgui.h"')
    utils.patchFile(backendsDir .. "/imgui_impl_sdl3.cpp", '"imgui%.h"',   '"../../external/imgui.h"')

    return ok
end

return dep
