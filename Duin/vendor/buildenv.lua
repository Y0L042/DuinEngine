-- buildenv.lua: the environment that dependency builds run in.
--
-- premake cannot change its own environment (no os.setenv), so the policy in
-- premakeCfg.lua (Cfg.env) is applied per command instead: utils.run writes each
-- command into a small batch file that starts with the `set` lines from lines().
--
--   buildenv.lines()   -> { 'set "CC="', 'set "CMAKE_GENERATOR=Visual Studio 18 2026"', ... }
--   buildenv.verify()  -> { errors = {...}, warnings = {...}, info = {...} }
--   buildenv.report(r) -> prints a verify() result
--
-- `premake5 --deps ENV` prints the report without building anything.

local Cfg = require "premakeCfg"

local buildenv = {}

-- Sorted names of the variables Cfg.env.set pins, for stable output.
local function setNames()
    local names = {}
    for name in pairs(Cfg.env.set) do table.insert(names, name) end
    table.sort(names)
    return names
end

-- The `set` lines that apply Cfg.env, cleared variables first.
function buildenv.lines()
    local out = {}
    for _, name in ipairs(Cfg.env.clear) do
        table.insert(out, 'set "' .. name .. '="')
    end
    for _, name in ipairs(setNames()) do
        table.insert(out, 'set "' .. name .. '=' .. Cfg.env.set[name] .. '"')
    end
    return out
end

local function readFirstLine(file)
    local f = io.open(file, "r")
    if not f then return nil end
    local line = f:read("*l")
    f:close()
    return line and line:match("^%s*(.-)%s*$")
end

local function toolFound(exe)
    if exe:find("[/\\]") then return os.isfile(exe) end
    return os.pathsearch(exe, os.getenv("PATH")) ~= nil
        or os.pathsearch(exe .. ".exe", os.getenv("PATH")) ~= nil
end

-- Checks the shell premake was started from. opts.daslang: also require the tools
-- the DASLANG build needs (perl for OpenSSL, LLVM for lld-link).
function buildenv.verify(opts)
    opts = opts or {}
    local r = { errors = {}, warnings = {}, info = {} }
    local function err(msg)  table.insert(r.errors, msg) end
    local function warn(msg) table.insert(r.warnings, msg) end
    local function info(msg) table.insert(r.info, msg) end

    -- Shell variables that the policy overrides or clears.
    for _, name in ipairs(Cfg.env.clear) do
        local v = os.getenv(name)
        if v and v ~= "" then
            info(name .. "=" .. v .. " is set in this shell; dependency builds clear it")
        end
    end
    for _, name in ipairs(setNames()) do
        local v = os.getenv(name)
        if v and v ~= "" and v ~= Cfg.env.set[name] then
            info(name .. "=" .. v .. " is set in this shell; dependency builds use " .. Cfg.env.set[name])
        end
    end

    -- Visual Studio and a stale MSVC developer environment. A shell that loaded the MSVC
    -- environment before a Visual Studio update still points at the old, now deleted
    -- toolset: MSBuild then fails with MSB8070 and CMake cannot find cl.exe.
    local stale = "The shell's MSVC environment is out of date (Visual Studio was probably updated)."
        .. " Open a new shell (in nushell you can also run msvc-refresh) and try again."
    if not Cfg.vs_path then
        err("Visual Studio not found (vswhere returned nothing)")
    else
        local msvcRoot = Cfg.vs_path .. "/VC/Tools/MSVC"
        local default = readFirstLine(Cfg.vs_path .. "/VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt")
        if default then info("MSVC default toolset: " .. default) end

        local vcVersion = os.getenv("VCToolsVersion")
        if vcVersion and vcVersion ~= "" then
            if not os.isdir(msvcRoot .. "/" .. vcVersion) then
                err("VCToolsVersion=" .. vcVersion .. " is not installed. " .. stale)
            elseif default and vcVersion ~= default then
                warn("VCToolsVersion=" .. vcVersion .. " differs from the default toolset " .. default)
            end
        end

        local vcInstall = os.getenv("VCToolsInstallDir")
        if vcInstall and vcInstall ~= "" and not os.isdir(vcInstall) then
            err("VCToolsInstallDir=" .. vcInstall .. " does not exist. " .. stale)
        end

        local live, dead = 0, {}
        for dir in (os.getenv("PATH") or ""):gmatch("[^;]+") do
            if dir:find("[/\\]MSVC[/\\][%d%.]+[/\\]") then
                if os.isdir(dir) then live = live + 1 else table.insert(dead, dir) end
            end
        end
        if #dead > 0 then
            local msg = "PATH has MSVC folders that no longer exist: " .. table.concat(dead, "; ")
            if live == 0 then err(msg .. ". " .. stale) else warn(msg) end
        end
    end

    -- Tools.
    local tools = {
        { "cmake",   Cfg.cmake_exe },
        { "MSBuild", Cfg.msbuild_exe },
        { "git",     "git" },
    }
    for _, t in ipairs(tools) do
        if toolFound(t[2]) then info(t[1] .. ": " .. t[2]) else err(t[1] .. " not found (" .. t[2] .. ")") end
    end
    if opts.daslang then
        if not Cfg.llvm_bin then
            err("LLVM for Windows (lld-link.exe + LLVM-C.dll) not found; DASLANG needs it. Install LLVM or set LLVM_ROOT.")
        end
        if not Cfg.perl_bin then
            warn("Native Windows perl not found; DASLANG needs it unless OpenSSL is already built. Install Strawberry Perl or set PERL_BIN.")
        end
    end

    return r
end

function buildenv.report(r)
    print("Build environment:")
    for _, m in ipairs(r.info)     do print("  info:    " .. m) end
    for _, m in ipairs(r.warnings) do print("  WARNING: " .. m) end
    for _, m in ipairs(r.errors)   do print("  ERROR:   " .. m) end
    print("  Policy applied to every command:")
    for _, line in ipairs(buildenv.lines()) do print("    " .. line) end
    if #r.errors == 0 then
        print("Environment OK.")
    else
        print(#r.errors .. " error(s): dependency builds will not start until they are fixed.")
    end
end

return buildenv
