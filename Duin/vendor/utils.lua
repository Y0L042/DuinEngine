-- utils.lua: shared helpers for the dependency build scripts (dep_*.lua).
--
-- Run every external command through utils.run (or the git/cmake/msbuild helpers
-- built on it): it applies the environment policy from premakeCfg.lua (Cfg.env),
-- streams output to the console AND the run's log file, and returns the real exit
-- status. Generator, architecture and build config come from premakeCfg.lua; dep
-- scripts should not hard-code them.

local Cfg = require "premakeCfg"
local buildenv = require "buildenv"

local utils = {}

utils.prevDir = ""

utils.colors = {
  reset = "\27[0m",    -- reset to default
  red   = "\27[31m",   -- red text
  green = "\27[32m",   -- green text
  yellow= "\27[33m",   -- yellow text
  blue  = "\27[34m",   -- blue text
}

-- ===== Logging ================================================================
-- While a log is open, the global print() also writes to the log file (without
-- colour codes), so everything a run prints ends up there.

utils.log = { file = nil, path = nil }
local rawPrint = print

local function stripAnsi(s)
    return (s:gsub("\27%[[%d;]*m", ""))
end

function utils.log.open(dir)
    os.mkdir(dir)
    utils.log.path = path.join(dir, os.date("log_%Y-%m-%d_%H-%M-%S.txt"))
    utils.log.file = io.open(utils.log.path, "w")
    if not utils.log.file then
        utils.log.path = nil
        rawPrint(utils.colors.red .. "Could not create log file in " .. dir .. utils.colors.reset)
        return nil
    end
    print = function(...)
        rawPrint(...)
        local parts = {}
        for i = 1, select("#", ...) do parts[i] = tostring((select(i, ...))) end
        utils.log.file:write(stripAnsi(table.concat(parts, "\t")), "\n")
        utils.log.file:flush()
    end
    return utils.log.path
end

function utils.log.close()
    print = rawPrint
    if utils.log.file then
        utils.log.file:close()
        utils.log.file = nil
    end
end

-- ===== Running commands =========================================================

-- Folder for the generated batch file (set by the runner to the log folder).
utils.runDir = os.getenv("TEMP") or "."

-- Runs one cmd.exe command line with the environment policy applied.
--   opts.env         = { NAME = "value" }  extra variables for this command only
--   opts.pathPrepend = "C:\\x;C:\\y"        folders to put in front of PATH
-- Returns ok (boolean), exit code.
--
-- The command goes into a batch file rather than straight to cmd /c: that gives the
-- `set` lines a clean place to live, and avoids cmd.exe's quote stripping when a
-- command line starts with a quote. Note that % is special in a batch file (write %%).
function utils.run(command, opts)
    opts = opts or {}
    print(utils.colors.yellow .. "Running: \n" .. utils.colors.green .. command .. utils.colors.reset)

    local lines = { "@echo off" }
    for _, l in ipairs(buildenv.lines()) do table.insert(lines, l) end
    if opts.env then
        local names = {}
        for name in pairs(opts.env) do table.insert(names, name) end
        table.sort(names)
        for _, name in ipairs(names) do
            table.insert(lines, 'set "' .. name .. '=' .. opts.env[name] .. '"')
        end
    end
    if opts.pathPrepend then
        table.insert(lines, 'set "PATH=' .. opts.pathPrepend .. ';%PATH%"')
    end
    table.insert(lines, command)
    table.insert(lines, "exit /b %errorlevel%")

    os.mkdir(utils.runDir)
    local bat = path.translate(path.join(utils.runDir, "_run.bat"), "\\")
    local f = io.open(bat, "w")
    if not f then
        print(utils.colors.red .. "Could not write " .. bat .. utils.colors.reset)
        return false, -1
    end
    f:write(table.concat(lines, "\r\n"), "\r\n")
    f:close()

    local p = io.popen('call "' .. bat .. '" 2>&1')
    if not p then
        print(utils.colors.red .. "Could not start: " .. command .. utils.colors.reset)
        return false, -1
    end
    for line in p:lines() do
        -- Progress output (git, cmake) redraws one line with \r: keep the final state.
        local last = line
        for seg in line:gmatch("[^\r]+") do last = seg end
        print(last)
    end
    local ok, _, code = p:close()
    ok = ok == true
    if not ok then
        print(utils.colors.red .. "Command failed (exit code " .. tostring(code) .. ")" .. utils.colors.reset)
    end
    return ok, code
end

-- Old name, kept for scripts that still use it.
utils.runCommand = utils.run

-- ===== git ===================================================================

local function gitOutput(folder, args)
    local out, code = os.outputof('git -C "' .. folder .. '" ' .. args)
    if code ~= 0 or not out then return nil end
    return out:match("^%s*(.-)%s*$")
end

-- Clones `repo` into `folder`, or updates an existing clone, then checks out the
-- pinned revision and verifies that HEAD really is on it.
--   spec = { folder, repo, ref = "<tag|commit>", branch = "<branch>", recursive = true, submodules = false }
-- ref: a tag ("tags/v1.0" or "v1.0") or commit to pin. branch: follow a branch instead.
-- With neither, the default branch is pulled. recursive: clone with --recursive (default true).
-- submodules: run `git submodule update --init --recursive` after the checkout. Returns ok.
function utils.gitFetch(spec)
    local folder, recursive = spec.folder, spec.recursive ~= false

    if not os.isdir(folder) then
        print("\t\tClone")
        local clone = "git clone"
            .. (recursive and " --recursive" or "")
            .. (spec.branch and (" -b " .. spec.branch) or "")
            .. " " .. spec.repo .. " " .. folder
        local attempts = 1 + (Cfg.git_retries or 0)
        local cloned = false
        for attempt = 1, attempts do
            cloned = utils.run(clone)
            if cloned then break end
            -- A failed clone can leave a partial folder behind that would look like a
            -- finished one next time: remove it before retrying.
            utils.deleteFolder(folder)
            if attempt < attempts then
                print(utils.colors.yellow .. "Clone failed, retrying (" .. attempt .. "/" .. (attempts - 1) .. ")" .. utils.colors.reset)
            end
        end
        if not cloned then return false end
    else
        print("\t\tFetch")
        utils.run('cd /d "' .. folder .. '" && git stash')
        -- Not fatal: offline, the pinned revision may already be present.
        utils.run('cd /d "' .. folder .. '" && git fetch --all --tags')
    end

    if spec.ref then
        if not utils.run('cd /d "' .. folder .. '" && git checkout ' .. spec.ref) then return false end
    elseif spec.branch then
        if not utils.run('cd /d "' .. folder .. '" && git checkout ' .. spec.branch) then return false end
        if not utils.run('cd /d "' .. folder .. '" && git pull origin ' .. spec.branch) then return false end
    else
        if not utils.run('cd /d "' .. folder .. '" && git pull') then return false end
    end

    if spec.submodules then
        if not utils.run('cd /d "' .. folder .. '" && git submodule update --init --recursive') then return false end
    end

    -- Verify the checkout.
    if spec.ref then
        local head = gitOutput(folder, "rev-parse HEAD")
        local want = gitOutput(folder, 'rev-parse "' .. spec.ref .. '^{commit}"')
        if not head or not want or head ~= want then
            print(utils.colors.red .. folder .. ": HEAD " .. tostring(head) .. " is not " .. spec.ref
                .. " (" .. tostring(want) .. ")" .. utils.colors.reset)
            return false
        end
    elseif spec.branch then
        local current = gitOutput(folder, "rev-parse --abbrev-ref HEAD")
        if current ~= spec.branch then
            print(utils.colors.red .. folder .. ": on branch " .. tostring(current) .. ", expected "
                .. spec.branch .. utils.colors.reset)
            return false
        end
    end

    print(folder .. " at " .. tostring(gitOutput(folder, "rev-parse --short HEAD")))
    return true
end

-- ===== CMake / MSBuild ================================================================

local function formatDefs(defs)
    local out = {}
    for _, d in ipairs(defs or {}) do
        table.insert(out, "-D" .. d)
    end
    return table.concat(out, " ")
end

-- Configures a CMake project with the generator and architecture from premakeCfg.
-- Always --fresh: a cache left by another generator or an older run cannot leak in.
--   spec = { src, build, defs = { "NAME=VALUE", ... }, opts = <utils.run opts> }
function utils.cmakeConfigure(spec)
    local command = '"' .. Cfg.cmake_exe .. '"'
        .. ' -S "' .. spec.src .. '" -B "' .. spec.build .. '"'
        .. ' -G "' .. Cfg.cmake_generator .. '" -A ' .. Cfg.cmake_arch
        .. ' --fresh'
    local defs = formatDefs(spec.defs)
    if defs ~= "" then command = command .. " " .. defs end
    return utils.run(command, spec.opts)
end

-- Builds a configured CMake project in Cfg.build_config (or spec.config).
--   spec = { build, config, jobs, target, opts = <utils.run opts> }
function utils.cmakeBuild(spec)
    local command = '"' .. Cfg.cmake_exe .. '" --build "' .. spec.build .. '"'
        .. " --config " .. (spec.config or Cfg.build_config)
    if spec.jobs then command = command .. " -j " .. spec.jobs end
    if spec.target then command = command .. " --target " .. spec.target end
    return utils.run(command, spec.opts)
end

-- Builds a Visual Studio solution with MSBuild from premakeCfg.
--   spec = { dir, sln, config, platform, extra }
function utils.msbuild(spec)
    local command = '"' .. Cfg.msbuild_exe .. '" "' .. spec.sln .. '"'
        .. " /p:Configuration=" .. (spec.config or Cfg.build_config)
        .. " /p:Platform=" .. (spec.platform or Cfg.cmake_arch)
    if spec.extra then command = command .. " " .. spec.extra end
    if spec.dir then command = 'cd /d "' .. spec.dir .. '" && ' .. command end
    return utils.run(command)
end

-- ===== Files and folders ========================================================

function utils.printCurrentDir()
    print(utils.colors.yellow .. "Current dir: " .. utils.colors.green .. os.getcwd() .. utils.colors.reset)
end

function utils.pushDir(newDir)
    utils.prevDir = os.getcwd()
    os.chdir(newDir)
    print(utils.colors.yellow .. "Pushed dir to " ..  utils.colors.green .. newDir .. utils.colors.reset)
end

function utils.popDir()
    if utils.prevDir then
        os.chdir(utils.prevDir)
        print(utils.colors.yellow .. "Popped dir to " ..  utils.colors.green .. utils.prevDir .. utils.colors.reset)
    end
end

function utils.fileExists(file)
    return os.isfile(file)
end

-- Deletes a folder and everything in it. Returns true if the folder is gone.
function utils.deleteFolder(folder)
    if not os.isdir(folder) then
        print("Folder does not exist: " .. folder)
        return true
    end
    os.execute('rd /s /q "' .. path.translate(folder, "\\") .. '"')
    local gone = not os.isdir(folder)
    print((gone and "Deleted folder: " or "COULD NOT DELETE folder: ") .. folder)
    return gone
end

-- Copies files from sourceDir to targetDir. A pattern without a wildcard names a file
-- that must exist; a wildcard pattern may match nothing. Returns ok.
-- (Plain Lua copies: the old xcopy version could fail silently.)
function utils.copyFiles(sourceDir, targetDir, patterns)
    os.mkdir(targetDir)
    local ok = true
    for _, pattern in ipairs(patterns) do
        local files = os.matchfiles(sourceDir .. "/" .. pattern)
        if #files == 0 and not pattern:find("[%*%?]") then
            print(utils.colors.red .. "Missing file to copy: " .. sourceDir .. "/" .. pattern .. utils.colors.reset)
            ok = false
        end
        for _, file in ipairs(files) do
            local copied, err = os.copyfile(file, targetDir .. "/" .. path.getname(file))
            if not copied then
                print(utils.colors.red .. "Copy failed: " .. file .. ": " .. tostring(err) .. utils.colors.reset)
                ok = false
            end
        end
    end
    print("\t\tCopied " .. table.concat(patterns, ", ") .. " to " .. targetDir .. (ok and "" or " (with errors)"))
    return ok
end

function utils.patchFile(filePath, pattern, replacement)
    local f = io.open(filePath, "r")
    if not f then return end
    local content = f:read("*all")
    f:close()
    local patched, count = content:gsub(pattern, replacement)
    if count > 0 then
        local out = io.open(filePath, "w")
        out:write(patched)
        out:close()
        print(utils.colors.yellow .. "Patched " .. count .. " occurrence(s) in " .. filePath .. utils.colors.reset)
    end
end

-- Checks that every file a dependency promises exists (paths relative to the vendor
-- folder; * and ? wildcards allowed). Returns ok, { missing paths }.
function utils.verifyOutputs(outputs)
    local missing = {}
    for _, file in ipairs(outputs or {}) do
        local found
        if file:find("[%*%?]") then
            found = #os.matchfiles(file) > 0
        else
            found = os.isfile(file)
        end
        if not found then table.insert(missing, file) end
    end
    return #missing == 0, missing
end

-- ===== Build status ==============================================================
-- build_status.log (TOML, one inline table per dependency). Absolute path, set by
-- dependencies.lua, since the dep scripts change directory while building.
utils.buildStatusFile = "build_status.log"

function utils.readBuildStatus()
    local entries = {}
    local f = io.open(utils.buildStatusFile, "r")
    if not f then return entries end
    for line in f:lines() do
        local name, status, date = line:match('^(%S+)%s*=%s*{%s*status%s*=%s*"(%u+)"%s*,%s*date%s*=%s*([%dT:%-]+)%s*}')
        if name then
            entries[name] = { status = status, date = date }
        end
    end
    f:close()
    return entries
end

local function writeBuildStatus(entries)
    local names = {}
    for n in pairs(entries) do table.insert(names, n) end
    table.sort(names)

    local f = io.open(utils.buildStatusFile, "w")
    if not f then
        print(utils.colors.red .. "Could not write " .. utils.buildStatusFile .. utils.colors.reset)
        return
    end
    f:write("# Written by premake5 --deps. View with: premake5 --deps STATUS\n")
    for _, n in ipairs(names) do
        local e = entries[n]
        f:write(string.format('%s = { status = "%s", date = %s }\n', n, e.status, e.date))
    end
    f:close()
end

-- status: "BUILT", "FAILED" or "SKIPPED" (true/false still mean BUILT/FAILED).
function utils.reportBuildStatus(name, status)
    if status == true then status = "BUILT" elseif status == false then status = "FAILED" end
    local entries = utils.readBuildStatus()
    entries[name] = { status = status, date = os.date("%Y-%m-%dT%H:%M:%S") }
    writeBuildStatus(entries)

    local color = (status == "BUILT") and utils.colors.green
        or (status == "SKIPPED") and utils.colors.yellow
        or utils.colors.red
    print(color .. name .. " -> " .. status .. utils.colors.reset)
end

-- Forgets a dependency's status (it shows as NOT BUILT again).
function utils.removeBuildStatus(name)
    local entries = utils.readBuildStatus()
    if entries[name] then
        entries[name] = nil
        writeBuildStatus(entries)
    end
end

return utils
