local utils = require "utils"

-- Fork of borisbat/dasImgui with a premake5.lua and bindings matched to our daslang.
-- Fetched only: dasimgui is built as a project of the main premake workspace.
local dep = {
    name    = "DASIMGUI",
    folder  = "dasimgui",
    after   = { "IMGUI", "DASLANG" }, -- patches the imgui.h that IMGUI copies
    outputs = { "dasimgui/premake5.lua" },
}

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = "https://github.com/Y0L042/dasImgui", branch = "DuinEngine" } then
        return false
    end

    -- Patch imgui.h: add data() method to ImVector
    -- Required by daScript's ast_handle.h ManagedVectorAnnotation.
    local imguiHeader = "../src/external/imgui.h"
    if not os.isfile(imguiHeader) then
        print("dasimgui: imgui.h not found at " .. imguiHeader .. " - cannot apply the data() patch")
        return false
    end
    utils.patchFile(imguiHeader,
        "(inline T%*           end%(%)"
        .. "                               "
        .. "{ return Data %+ Size; })",
        "inline T*           data()"
        .. "                              "
        .. "{ return Data; }\n"
        .. "    inline const T*     data() const"
        .. "                        "
        .. "{ return Data; }\n"
        .. "    %1")

    -- The patch must be there (it is a no-op when imgui.h was already patched).
    local f = io.open(imguiHeader, "r")
    local content = f:read("*all")
    f:close()
    if not content:find("inline T*           data()", 1, true) then
        print("dasimgui: imgui.h has no ImVector::data() after patching - the patch pattern no longer matches")
        return false
    end
    return true
end

return dep
