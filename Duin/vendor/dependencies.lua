-- dependencies.lua: the `premake5 --deps` runner.
--
--   premake5 --deps [--DEP ...]            fetch and build (all, or the flagged deps)
--   premake5 --deps --trim [--DEP ...]     run each dep's trim() (deletes build leftovers,
--                                          keeps built libs and headers); deps without one
--                                          are skipped
--   premake5 --deps --clean [--DEP ...]    delete the dependency folders
--   premake5 --deps STATUS                 last recorded result of every dep
--   premake5 --deps ENV                    check the shell environment, build nothing
--   --yes                                  answer the confirmation prompt with yes
--
-- Every run except STATUS/ENV logs to Duin/vendor/<Cfg.log_dir>/log_<date>_<time>.txt.
--
-- Each dep_*.lua returns a table:
--   name     option name / status key, e.g. "SDL3"
--   folder   its folder under Duin/vendor (deleted by --clean)
--   after    names of deps that must be BUILT first (they must come earlier in the list)
--   outputs  files that must exist after a successful build (relative to Duin/vendor,
--            wildcards allowed); a build that returns true without them is FAILED
--   build()  fetches and builds; returns true on success
--   trim()   optional
--
-- One failure does not stop the run: deps that need a failed or skipped dep are
-- SKIPPED, the rest still build, and premake exits with code 1.

local Cfg = require "premakeCfg"
local utils = require "utils"
local buildenv = require "buildenv"

local vendorDeps = {}

-- Single source of truth for build order. Flagged builds follow this order too.
local dependencies_ordered = {
    -- Core utility libraries (header-only / standalone)
    require "dep_fmt",
    require "dep_spdlog",
    require "dep_toml11",
    require "dep_rapidjson",
    require "dep_reflectcpp",
    require "dep_doctest",

    -- Platform & rendering
    require "dep_sdl3",
    require "dep_bx",     -- before BIMG and BGFX (BGFX uses bx's genie)
    require "dep_bimg",   -- before BGFX
    require "dep_bgfx",

    -- UI (copied into src/external)
    require "dep_imgui",
    require "dep_imguizmo", -- after IMGUI

    -- ECS, physics, assets, profiling
    require "dep_flecs",
    require "dep_jolt",
    require "dep_physx",
    require "dep_assimp",
    require "dep_tracy",

    -- Scripting (daslang + bindings)
    require "dep_daslang",
    require "dep_dasimgui",              -- after IMGUI (patches the copied imgui.h) and DASLANG
    require "dep_flecsdaslangbindings",  -- after FLECS and DASLANG
    require "dep_dastoml",
}

-- Catch contract mistakes at load time rather than halfway through a long run.
do
    local seen = {}
    for i, dep in ipairs(dependencies_ordered) do
        assert(type(dep) == "table" and type(dep.name) == "string",
            "dependencies.lua: entry " .. i .. " is not a dependency table")
        assert(type(dep.build) == "function", dep.name .. ": missing build()")
        assert(type(dep.folder) == "string", dep.name .. ": missing folder")
        for _, a in ipairs(dep.after or {}) do
            assert(seen[a], dep.name .. ": 'after' dependency " .. a .. " must come earlier in the list")
        end
        seen[dep.name] = true
    end
end

newoption {
    trigger     = "deps",
    description = "Fetch and build dependencies (all, or those flagged with --<NAME>)"
}
newoption {
    trigger     = "trim",
    description = "With --deps: run each dependency's trim() (deletes build leftovers, keeps libs and headers)"
}
newoption {
    trigger     = "clean",
    description = "With --deps: delete the dependency folders"
}
newoption {
    trigger     = "yes",
    description = "With --deps: answer the confirmation prompt with yes"
}

for _, dep in ipairs(dependencies_ordered) do
    newoption {
        trigger     = dep.name,
        description = "Select dependency " .. dep.name .. " for --deps"
    }
end

-- Flagged deps in build order, or all of them when none are flagged.
local function selectedDependencies()
    local flagged = {}
    for _, dep in ipairs(dependencies_ordered) do
        if _OPTIONS[dep.name] then
            table.insert(flagged, dep)
        end
    end
    if #flagged == 0 then return dependencies_ordered, true end
    return flagged, false
end

local function confirm(question, lines)
    for _, line in ipairs(lines) do print(line) end
    if _OPTIONS["yes"] then
        print("\n" .. question .. " (yes/n)? yes (--yes)")
        return true
    end
    local answer
    repeat
        io.write("\n" .. question .. " (yes/n)? ")
        io.flush()
        answer = io.read()
    until answer == "yes" or answer == "n" or answer == nil
    if utils.log.file then utils.log.file:write("Answer: " .. tostring(answer) .. "\n") end
    return answer == "yes"
end

local function depList(selected, describe)
    local lines = {}
    for _, dep in ipairs(selected) do
        table.insert(lines, "  - " .. (describe and describe(dep) or dep.name))
    end
    return lines
end

-- Prints the end-of-run table and returns the process exit code.
local function summary(title, results)
    local c = utils.colors
    local counts, failed = {}, false
    print("\n" .. title .. ":")
    for _, r in ipairs(results) do
        local color = (r.status == "BUILT" or r.status == "TRIMMED" or r.status == "DELETED") and c.green
            or (r.status == "SKIPPED") and c.yellow
            or c.red
        print(string.format("  %-22s %s%-8s%s %s", r.name, color, r.status, c.reset, r.reason or ""))
        counts[r.status] = (counts[r.status] or 0) + 1
        if r.status == "FAILED" or (r.status == "SKIPPED" and r.counts) then failed = true end
    end
    local parts = {}
    for status, n in pairs(counts) do table.insert(parts, n .. " " .. status:lower()) end
    table.sort(parts)
    print("\n" .. table.concat(parts, ", "))
    if utils.log.path then print("Log: " .. utils.log.path) end
    return failed and 1 or 0
end

local function openLog(vendorDir)
    utils.runDir = path.join(vendorDir, Cfg.log_dir)
    local logPath = utils.log.open(utils.runDir)
    print("premake5 " .. table.concat(_ARGV, " "))
    print("Started " .. os.date("%Y-%m-%d %H:%M:%S") .. (logPath and ("  log: " .. logPath) or ""))
end

-- ===== Build ======================================================================

local function build(vendorDir, selected, all)
    local needsDaslang = false
    for _, dep in ipairs(selected) do
        if dep.name == "DASLANG" then needsDaslang = true end
    end
    local env = buildenv.verify({ daslang = needsDaslang })
    buildenv.report(env)
    if #env.errors > 0 then
        print(utils.colors.red .. "\nNot building: fix the environment errors above." .. utils.colors.reset)
        return 1
    end

    local lines = { "\nThis will fetch and rebuild " .. (all and "ALL" or "the following") .. " dependencies:" }
    for _, l in ipairs(depList(selected)) do table.insert(lines, l) end
    if all then table.insert(lines, "\nThis may take a long time.") end
    if not confirm("Continue with this operation", lines) then
        print("Operation aborted.")
        return 1
    end

    print("Building dependencies...")
    utils.printCurrentDir()

    local results, byName = {}, {}
    for _, dep in ipairs(selected) do
        os.chdir(vendorDir)
        print("\n -> " .. dep.name)
        print("START: " .. dep.name)

        -- Prerequisites: a result from this run, or the recorded status otherwise.
        local recorded = utils.readBuildStatus()
        local reason
        for _, a in ipairs(dep.after or {}) do
            local r = byName[a]
            if r and r.status ~= "BUILT" then
                reason = "needs " .. a .. " (" .. r.status:lower() .. " in this run)"
            elseif not r and not (recorded[a] and recorded[a].status == "BUILT") then
                reason = "needs " .. a .. " (not built; add --" .. a .. ")"
            end
            if reason then break end
        end

        local status
        if reason then
            status = "SKIPPED"
        else
            local called, ret = pcall(dep.build)
            os.chdir(vendorDir)
            if not called then
                status, reason = "FAILED", "error: " .. tostring(ret)
                print(utils.colors.red .. dep.name .. ": " .. tostring(ret) .. utils.colors.reset)
            elseif ret ~= true then
                status, reason = "FAILED", "a build step failed (see log)"
            else
                local ok, missing = utils.verifyOutputs(dep.outputs)
                if ok then
                    status = "BUILT"
                else
                    status, reason = "FAILED", "missing output: " .. table.concat(missing, ", ")
                    for _, m in ipairs(missing) do
                        print(utils.colors.red .. dep.name .. ": expected output missing: " .. m .. utils.colors.reset)
                    end
                end
            end
        end

        if reason and status == "SKIPPED" then print(dep.name .. ": skipped, " .. reason) end
        utils.reportBuildStatus(dep.name, status)
        print("END: " .. dep.name)

        local r = { name = dep.name, status = status, reason = reason, counts = true }
        table.insert(results, r)
        byName[dep.name] = r
    end

    os.chdir(vendorDir)
    return summary("Dependency build results", results)
end

-- ===== Trim =======================================================================

local function trim(vendorDir, selected)
    if not confirm("Trim build leftovers of these dependencies", depList(selected)) then
        print("Operation aborted.")
        return 1
    end

    local results = {}
    for _, dep in ipairs(selected) do
        os.chdir(vendorDir)
        if type(dep.trim) ~= "function" then
            print(dep.name .. ": no trim function - skipped")
            table.insert(results, { name = dep.name, status = "SKIPPED", reason = "no trim function" })
        else
            print("TRIM: " .. dep.name)
            local called, ret = pcall(dep.trim)
            if called and ret ~= false then
                table.insert(results, { name = dep.name, status = "TRIMMED" })
            else
                local reason = called and "trim() reported failure" or ("error: " .. tostring(ret))
                print(utils.colors.red .. dep.name .. ": " .. reason .. utils.colors.reset)
                table.insert(results, { name = dep.name, status = "FAILED", reason = reason })
            end
        end
    end

    os.chdir(vendorDir)
    return summary("Trim results", results)
end

-- ===== Clean ======================================================================

local function clean(vendorDir, selected)
    local lines = { "This will DELETE these dependency folders:" }
    for _, l in ipairs(depList(selected, function(dep)
        return dep.name .. ": " .. path.join(vendorDir, dep.folder)
    end)) do table.insert(lines, l) end
    table.insert(lines, "Files they copied into Duin/src/external are kept.")
    if not confirm("Delete them", lines) then
        print("Operation aborted.")
        return 1
    end

    local results = {}
    for _, dep in ipairs(selected) do
        os.chdir(vendorDir)
        if utils.deleteFolder(path.join(vendorDir, dep.folder)) then
            utils.removeBuildStatus(dep.name)
            table.insert(results, { name = dep.name, status = "DELETED" })
        else
            table.insert(results, { name = dep.name, status = "FAILED", reason = "could not delete " .. dep.folder })
        end
    end

    os.chdir(vendorDir)
    return summary("Clean results", results)
end

-- ===== Entry point =================================================================

-- `premake5 --deps STATUS` / `--deps ENV`: premake parses the word as the action.
local function action()
    return (_ACTION or ""):upper()
end

function vendorDeps.isStatusRequest()
    return action() == "STATUS"
end

-- Runs the requested --deps mode from vendorDir. Returns the process exit code.
function vendorDeps.main(vendorDir)
    utils.buildStatusFile = path.join(vendorDir, "build_status.log")

    if action() == "STATUS" then
        vendorDeps.status(vendorDir)
        return 0
    end
    if action() == "ENV" then
        local env = buildenv.verify({ daslang = true })
        buildenv.report(env)
        return #env.errors > 0 and 1 or 0
    end
    if _OPTIONS["trim"] and _OPTIONS["clean"] then
        print("Use either --trim or --clean, not both.")
        return 1
    end

    local selected, all = selectedDependencies()
    local startDir = os.getcwd()
    openLog(vendorDir)
    os.chdir(vendorDir)

    local ok, code = pcall(function()
        if _OPTIONS["clean"] then return clean(vendorDir, selected) end
        if _OPTIONS["trim"] then return trim(vendorDir, selected) end
        return build(vendorDir, selected, all)
    end)
    if not ok then
        print(utils.colors.red .. "Dependency run aborted: " .. tostring(code) .. utils.colors.reset)
        code = 1
    end

    print("Finished " .. os.date("%Y-%m-%d %H:%M:%S") .. " (exit code " .. code .. ")")
    utils.log.close()
    os.chdir(startDir)
    return code
end

-- Print the last recorded build result of every dependency, in build order.
function vendorDeps.status(vendorDir)
    utils.buildStatusFile = path.join(vendorDir, "build_status.log")
    local entries = utils.readBuildStatus()
    local c = utils.colors
    local built, failed, skipped, missing = 0, 0, 0, 0

    print("Dependency build status (" .. utils.buildStatusFile .. "):")
    for _, dep in ipairs(dependencies_ordered) do
        local e = entries[dep.name]
        local status, color, date
        if not e then
            status, color, date = "NOT BUILT", c.yellow, ""
            missing = missing + 1
        elseif e.status == "BUILT" then
            status, color, date = e.status, c.green, e.date
            built = built + 1
        elseif e.status == "SKIPPED" then
            status, color, date = e.status, c.yellow, e.date
            skipped = skipped + 1
        else
            status, color, date = e.status, c.red, e.date
            failed = failed + 1
        end
        print(string.format("  %-22s %s%-10s%s %s", dep.name, color, status, c.reset, date))
    end
    print(string.format("\n%d built, %d failed, %d skipped, %d not built", built, failed, skipped, missing))
end

return vendorDeps
