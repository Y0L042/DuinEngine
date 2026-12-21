local utils = require "utils"

-- Not built here: the sources are copied into Duin/src/external/imguizmo.
local dep = {
    name    = "IMGUIZMO",
    folder  = "imguizmo",
    after   = { "IMGUI" },
    outputs = { "../src/external/imguizmo/ImGuizmo.h", "../src/external/imguizmo/ImGuizmo.cpp" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/CedricGuillemet/ImGuizmo.git", ref = "a15acd8" } then
        return false
    end

    local targetDir = "../src/external/imguizmo"
    local ok = utils.copyFiles(dep.folder, targetDir, { "*.h", "*.hpp", "*.c", "*.cpp" })

    -- Patch include paths: upstream uses "imgui.h"/"imgui_internal.h" but we keep imgui in external/
    local files = os.matchfiles(targetDir .. "/*.cpp")
    for _, f in ipairs(os.matchfiles(targetDir .. "/*.h")) do
        table.insert(files, f)
    end
    for _, f in ipairs(files) do
        utils.patchFile(f, '"imgui_internal%.h"', '"external/imgui_internal.h"')
        utils.patchFile(f, '"imgui%.h"',           '"external/imgui.h"')
    end

    return ok
end

return dep
