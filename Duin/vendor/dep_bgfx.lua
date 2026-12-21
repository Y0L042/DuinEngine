local Cfg = require "premakeCfg"
local utils = require "utils"

-- genie action and output folder names, e.g. "vs2026" -> .build/projects/vs2026, .build/win64_vs2026
local vs = Cfg.VISUAL_STUDIO:lower()

local dep = {
    name    = "BGFX",
    folder  = "bgfx",
    after   = { "BX", "BIMG" },
    outputs = {
        "bgfx/.build/win64_" .. vs .. "/bin/bgfx" .. Cfg.build_config .. ".lib",
        "bgfx/.build/win64_" .. vs .. "/bin/bx" .. Cfg.build_config .. ".lib",
        "bgfx/.build/win64_" .. vs .. "/bin/bimg" .. Cfg.build_config .. ".lib",
        "../src/external/bgfx_utils.h",
        "../src/external/backends/fs_ocornut_imgui.bin.h",
    },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/bkaradzic/bgfx", ref = "8532b2c", submodules = true } then
        return false
    end

    if not utils.run('cd /d "' .. dep.folder .. '" && ..\\bx\\tools\\bin\\windows\\genie ' .. vs) then
        return false
    end

    -- Patch genie-generated vcxproj files to use the workspace CRT (MD/MDd).
    -- genie always emits static-CRT entries; /p:RuntimeLibrary= on msbuild is
    -- ignored for this property, so we rewrite the XML directly.
    local vcxprojDir = dep.folder .. "/.build/projects/" .. vs
    if Cfg.CRT ~= "MT" then
        for _, proj in ipairs({ "bgfx", "bimg", "bimg_decode", "bx" }) do
            local file = vcxprojDir .. "/" .. proj .. ".vcxproj"
            utils.patchFile(file,
                "<RuntimeLibrary>MultiThreadedDebug</RuntimeLibrary>",
                "<RuntimeLibrary>MultiThreadedDebugDLL</RuntimeLibrary>")
            utils.patchFile(file,
                "<RuntimeLibrary>MultiThreaded</RuntimeLibrary>",
                "<RuntimeLibrary>MultiThreadedDLL</RuntimeLibrary>")
        end
    end

    local ok = utils.msbuild{
        dir   = vcxprojDir,
        sln   = "bgfx.slnx",
        extra = '/p:CLCompileAdditionalOptions="/Zc:__cplusplus"',
    }

    -- Copy example helper files to external/
    ok = utils.copyFiles(dep.folder .. "/examples/common", "../src/external", {
        "bgfx_utils.cpp", "bgfx_utils.h",
        "camera.cpp", "camera.h",
        "common.h",
        "example-glue.cpp",
    }) and ok

    -- Copy debugdraw sources to external/bgfx/
    ok = utils.copyFiles(dep.folder .. "/examples/common/debugdraw", "../src/external/bgfx", {
        "*.cpp", "*.h", "*.sc",
    }) and ok

    -- Copy imgui shader binaries to external/backends/
    ok = utils.copyFiles(dep.folder .. "/examples/common/imgui", "../src/external/backends", {
        "fs_ocornut_imgui.bin.h", "vs_ocornut_imgui.bin.h",
        "fs_ocornut_imgui.sc", "vs_ocornut_imgui.sc",
    }) and ok

    return ok
end

return dep
