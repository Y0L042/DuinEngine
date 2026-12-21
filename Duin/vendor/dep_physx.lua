local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "PHYSX",
    folder  = "physx",
    after   = {},
    -- PhysX names its output folder after the toolset (e.g. win.x86_64.vc143.md), so match any.
    outputs = { "physx/physx/bin/*/" .. Cfg.build_config:lower() .. "/PhysXFoundation_static.lib" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/NVIDIA-Omniverse/PhysX", ref = "tags/107.3-physx-5.6.1" } then
        return false
    end

    local physxRoot = path.getabsolute(dep.folder .. "/physx")

    -- Create vc18win64.xml from vc17win64.xml if it doesn't exist
    local presetDir    = physxRoot .. "/buildtools/presets/public"
    local presetFile   = presetDir .. "/vc18win64.xml"
    local sourcePreset = presetDir .. "/vc17win64.xml"
    if not os.isfile(presetFile) and os.isfile(sourcePreset) then
        local src = io.open(sourcePreset, "r")
        local presetData = src:read("*all"):gsub("vc17", "vc18")
        src:close()
        local outFile = io.open(presetFile, "w")
        outFile:write(presetData)
        outFile:close()
        print("Created vc18win64.xml preset from vc17win64.xml.")
    end

    -- Patch: remove PUBLIC_RELEASE from the external DLL copy guard so freeglut/PhysXDevice
    -- are not required when building without snippets (PX_BUILDSNIPPETS=False).
    utils.patchFile(physxRoot .. "/source/compiler/cmake/windows/CMakeLists.txt",
        "IF%(PX_COPY_EXTERNAL_DLL OR PUBLIC_RELEASE%)",
        "IF(PX_COPY_EXTERNAL_DLL)")

    utils.deleteFolder(physxRoot .. "/bin")
    return utils.cmakeConfigure{
        src   = physxRoot .. "/compiler/public",
        build = physxRoot .. "/compiler/vc18win64",
        defs  = {
            'PHYSX_ROOT_DIR="' .. physxRoot .. '"',
            'PX_OUTPUT_LIB_DIR="' .. physxRoot .. '"',
            'PX_OUTPUT_BIN_DIR="' .. physxRoot .. '"',
            "TARGET_BUILD_PLATFORM=windows",
            "PX_GENERATE_STATIC_LIBRARIES=True",
            "PX_BUILDSNIPPETS=False",
            "PX_BUILDPVDRUNTIME=True",
            "NV_USE_STATIC_WINCRT=" .. ((Cfg.CRT == "MT") and "True" or "False"),
            "NV_USE_DEBUG_WINCRT=True",
            "PX_FLOAT_POINT_PRECISE_MATH=False",
        },
    } and utils.cmakeBuild{ build = physxRoot .. "/compiler/vc18win64" }
end

return dep
