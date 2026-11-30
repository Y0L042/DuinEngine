SolutionRoot = ".."
ProjectRoot = "."

project "DuinTests"
location ""
kind "ConsoleApp"
language "C++"

externalanglebrackets "On"
linkoptions { "-IGNORE:4006" }
externalwarnings "Off"

dependson { "Duin" }

targetdir("bin/" .. outputdir .. "/%{prj.name}")
objdir("bin-int/" .. outputdir .. "/%{prj.name}")

files
{
    "./src/**.h",
    "./src/**.hpp",
    "./src/**.cpp",
}

includedirs(prependRoot(SolutionRoot, global_includedirs))
includedirs
{
    ProjectRoot .. "/src",
}

externalincludedirs(prependRoot(SolutionRoot, global_externalincludedirs))

libdirs(prependRoot(SolutionRoot, global_libdirs))

defines(global_defines)
defines
{
    "NOMINMAX",
    "DN_ALLOW_ASSERT_FAILS",
    "DN_HEADLESS",
    "DN_TESTING",
    "DAS_SMART_PTR_DEBUG=1",
    "DAS_ENABLE_DYN_INCLUDES=1",
    "DAS_ENABLE_EXCEPTIONS=1",
}

links(global_links)

postbuildcommands
{
    '{COPYDIR} "' .. path.getabsolute("scripts") .. '" "%{cfg.targetdir}/scripts"',
    '{COPYFILE} "' .. daslang_dll_src .. '" "%{cfg.targetdir}/libDaScriptDyn.dll"',
    '{COPYFILE} "' .. daslang_runtime_dll_src .. '" "%{cfg.targetdir}/libDaScriptDyn_runtime.dll"',
}

filter { "files:**/external/**" }
enablepch "Off"
warnings "Off"
pchheader ""
filter {}

filter { "files:**/vendor/**" }
enablepch "Off"
warnings "Off"
pchheader ""
filter {}

-- Script test files include daScript headers that conflict with any PCH
filter "files:**/Script/**"
enablepch "Off"
pchheader ""
filter {}

filter "system:windows"
buildoptions { "/openmp" }
cppdialect "C++23"

filter "action:vs*"
buildoptions {
    "/utf-8",
    '/Zc:__cplusplus',
    '/Zc:preprocessor',
    '/bigobj'
}
multiprocessorcompile "On"
filter {}

filter "configurations:Debug"
defines "DN_DEBUG"
symbols "On"
-- Enable code coverage for Debug builds
-- buildoptions { "/Z7" }  -- Full symbolic debug information
-- linkoptions { "/PROFILE" }  -- Enable profiling/coverage
-- flags { "NoIncrementalLink" }  -- Required for /PROFILE

filter "configurations:DebugCoverage"
defines "DN_DEBUG"
symbols "On"
-- Enable code coverage for Debug builds
buildoptions { "/Z7" }             -- Full symbolic debug information
linkoptions { "/PROFILE" }         -- Enable profiling/coverage
incrementallink "Off"              -- Required for /PROFILE

filter "configurations:Release"
defines "DN_RELEASE"
optimize "On"

filter "configurations:Dist"
defines "DN_DIST"
optimize "On"

filter "configurations:Archive"
defines "DN_ARCHIVE"
symbols "On"
