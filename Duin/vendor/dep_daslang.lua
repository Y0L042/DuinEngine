local Cfg = require "premakeCfg"
local utils = require "utils"

local dep = {
    name    = "DASLANG",
    folder  = "daslang",
    after   = {},
    outputs = {
        "daslang/lib/" .. Cfg.build_config .. "/libDaScriptDyn.lib",
        "daslang/lib/" .. Cfg.build_config .. "/libDaScriptDyn_runtime.lib",
        "daslang/lib/" .. Cfg.build_config .. "/libUriParser.lib",
    },
}

local repo     = "https://github.com/GaijinEntertainment/daScript"
local checkout = "f9fec66" --(fixes cache error) -- "v0.6.5" -- "6e38cb3" -- "v0.6.2-RC3"

-- Source for lld-link.exe. Must be an MSVC-targeting LLVM (x86_64-pc-windows-msvc)
-- with bin/lld-link.exe + bin/LLVM-C.dll; the MSYS2 clang64 mingw layout is the one
-- daslang explicitly rejects in modules/dasLLVM/CMakeLists.txt. Resolved in premakeCfg.
local llvm_bin = Cfg.llvm_bin

function dep.build()
    if not utils.gitFetch{ folder = dep.folder, repo = repo, ref = checkout } then
        return false
    end

    -- Paths below are relative to the daslang folder.
    utils.pushDir(dep.folder)

    local defs = {
        "CMAKE_BUILD_TYPE=" .. Cfg.build_config,
        "DAS_TUTORIAL_DISABLED=ON",
        "DAS_TESTS_DISABLED=ON",
        "DAS_AOT_EXAMPLES_DISABLED=ON",
        "DAS_GLFW_DISABLED=ON",
        "DAS_IMGUI_DISABLED=OFF",
        "DAS_CLANG_BIND_DISABLED=OFF",
        "DAS_LLVM_DISABLED=OFF",
        "DAS_HV_DISABLED=OFF",
        "DAS_SQLITE_DISABLED=OFF",
    }

    -- dasHV (needed by DuinDasHost's libhv) links OpenSSL. vcpkg is only used for a
    -- prebuilt one: classic-mode vcpkg has it under installed/x64-windows; VS's bundled
    -- vcpkg is manifest-only and never does.
    local pathPrepend = nil
    local vcpkg = Cfg.vcpkg_root
    local vcpkg_openssl = vcpkg and (vcpkg .. "/installed/x64-windows")
    if vcpkg_openssl and os.isdir(vcpkg_openssl .. "/include/openssl") then
        print("\t\tUsing vcpkg OpenSSL at " .. vcpkg_openssl)
        table.insert(defs, 'CMAKE_TOOLCHAIN_FILE="' .. vcpkg .. '/scripts/buildsystems/vcpkg.cmake"')
        table.insert(defs, "VCPKG_TARGET_TRIPLET=x64-windows")
        table.insert(defs, 'OPENSSL_ROOT_DIR="' .. vcpkg_openssl .. '"')
        table.insert(defs, 'OPENSSL_INCLUDE_DIR="' .. vcpkg_openssl .. '/include"')
    else
        -- Otherwise dasHV builds OpenSSL 3.5.1 from source into OPENSSL_ROOT_DIR. Point it
        -- outside build/ (deleted after a successful build) so it is built only once.
        local openssl = os.getenv("DASLANG_OPENSSL_DIR")
        openssl = (openssl and openssl ~= "") and path.translate(openssl, "/") or path.getabsolute("_openssl")
        table.insert(defs, 'OPENSSL_ROOT_DIR="' .. openssl .. '"')

        if os.isfile(openssl .. "/lib/libcrypto.lib") then
            print("\t\tUsing previously built OpenSSL at " .. openssl)
        else
            -- `perl Configure` runs inside the MSBuild step and resolves perl from PATH,
            -- where Git Bash's MSYS perl fails. Fail now rather than mid-build.
            if not Cfg.perl_bin then
                utils.popDir()
                error("dep_daslang: OpenSSL must be built from source, which needs a native Windows perl.\n" ..
                      "  Install Strawberry Perl (winget install StrawberryPerl.StrawberryPerl) or set PERL_BIN.\n" ..
                      "  Alternatively set DASLANG_OPENSSL_DIR to an existing OpenSSL install.")
            end
            print("\t\tBuilding OpenSSL from source into " .. openssl .. " (perl: " .. Cfg.perl_bin .. ")")
            pathPrepend = path.translate(Cfg.perl_bin, "\\")
            if Cfg.nasm_bin then
                pathPrepend = pathPrepend .. ";" .. path.translate(Cfg.nasm_bin, "\\")
            else
                print("\t\tWarning: NASM not found - OpenSSL Configure may fail. Install NASM or set NASM_BIN.")
            end
        end
    end

    table.insert(defs, 'CMAKE_CXX_FLAGS_DEBUG="/DDAS_SMART_PTR_DEBUG=1 /DDAS_ENABLE_EXCEPTIONS=1"')
    -- daslang's CMakeCommon.txt branches on WIN32, not on the compiler, and emits
    -- MSVC-only flags (/HEAP, /arch:AVX2, /Z7, /std:c++17); the Visual Studio generator
    -- from premakeCfg (enforced by utils.cmakeConfigure) guarantees MSVC.
    table.insert(defs, "CMAKE_MSVC_RUNTIME_LIBRARY=" .. Cfg.cmake_crt_debug)

    local runOpts = { pathPrepend = pathPrepend }

    -- cmakeConfigure runs with --fresh, so a leftover build/ (failed run, or copied from
    -- another machine) cannot keep stale cached values like CMAKE_TOOLCHAIN_FILE, while
    -- already-built objects (e.g. OpenSSL) are kept.
    if not utils.cmakeConfigure{ src = ".", build = "build", defs = defs, opts = runOpts } then
        print("dep_daslang: CMake configure failed - see output above.")
        utils.popDir()
        return false
    end

    -- daslang compiles its utility exes with its own `daslang -exe`, whose JIT backend
    -- shells out to lld-link.exe. module_jit.cpp find_linker probes
    -- <das_root>/bin/lld-link.exe (FLAT bin/, not bin/<Config>/ -- getDasRoot strips the
    -- config subdir) then falls back to PATH. daslang's own CMake would copy it, but
    -- modules/dasLLVM/CMakeLists.txt gates that on a sentinel keyed to lib/LLVM.dll
    -- alone -- with LLVM.dll already present the copy never runs. Stage it ourselves.
    if not os.isfile("bin/lld-link.exe") then
        if not llvm_bin then
            utils.popDir()
            error("dep_daslang: MSVC-targeting LLVM (lld-link.exe + LLVM-C.dll) not found. " ..
                  "Install LLVM for Windows or set LLVM_ROOT to its install folder.")
        end
        os.mkdir("bin")
        local copied, cperr = os.copyfile(llvm_bin .. "/lld-link.exe", "bin/lld-link.exe")
        if not copied then
            utils.popDir()
            error("dep_daslang: failed to copy lld-link.exe: " .. tostring(cperr))
        end
        print("\t\tStaged lld-link.exe from " .. llvm_bin)
    end

    -- -j 1 avoids build concurrency errors
    local ok = utils.cmakeBuild{ build = "build", jobs = 1, opts = runOpts }

    if ok then
        utils.deleteFolder("build")
    else
        print("dep_daslang: build FAILED - leaving build/ for diagnosis.")
    end

    utils.popDir()
    return ok
end

return dep
