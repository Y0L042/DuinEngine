#include "dnpch.h"
#include "Script.h"
#include <Duin/Core/Debug/DNLog.h>
#include <Duin/Core/Debug/DNAssert.h>
#include <Duin/IO/Filesystem.h>
#include <daScript/ast/ast_serializer.h>
#include <chrono>
#include <memory>
#include <algorithm>
#include <format>
#include <string>
#include <sstream>
#include <regex>
#include <daScript/ast/ast.h>
#include <daScript/simulate/aot.h>
#include <daScript/daScriptModule.h>
#include <daScript/misc/smart_ptr.h>
#include <daScript/misc/sysos.h>
#include <daScript/simulate/fs_file_info.h>
#include <daScript/simulate/simulate.h>
#include <daScript/ast/dyn_modules.h>
#include <vecmath/dag_vecMathDecl.h>

// =============================================================================
//  Construction / destruction
// =============================================================================

duin::Script::Script()
{
}

duin::Script::Script(const std::string &relScriptPath) : scriptPath(relScriptPath)
{
}

duin::Script::~Script()
{
    ResetScript();
}

// =============================================================================
//  Configuration (setters) — call before Compile()
// =============================================================================

void duin::Script::SetScriptPath(const std::string &path)
{
    scriptPath = path;
}

std::string duin::Script::GetScriptPath()
{
    return scriptPath;
}

void duin::Script::SetDasRoot(const std::string &path)
{
    // An invalid or empty path falls back to DUIN_DAS_ROOT, then the engine's vendored daslang
    std::string root = duin::fs::ResolveDasRoot(path);
    if (duin::fs::IsPathInvalid(root))
    {
        DN_CORE_ERROR(
            "Could not locate daslang root (daslib/builtin.das). Requested <{}>. "
            "Pass --dasroot <path>, set DUIN_DAS_ROOT, or run from inside the Duin source tree.",
            path);
        return;
    }
    if (!path.empty() && root != duin::fs::EnsureUnixPath(path))
    {
        DN_CORE_WARN("daslang root <{}> is invalid, using <{}>", path, root);
    }
    das::setDasRoot(root);
}

void duin::Script::SetProjectFile(const std::string &path)
{
    // Accepts INVALID_PATH (e.g. a failed fs::FindProjectFile) as "no project file"
    if (duin::fs::IsPathInvalid(path))
    {
        DN_CORE_WARN("No daslang project file found, compiling without one");
        projectFile.clear();
        return;
    }
    projectFile = path;
}

void duin::Script::SetProfiling(bool enable)
{
    enableProfiling = enable;
}

void duin::Script::SetJitMode(JitMode mode, bool cached)
{
    jitEnabled = mode;
    jitNoCache = !cached;
}

void duin::Script::SetOverrideContent(const std::string &path, const std::string &content)
{
    overridePath = path;
    overrideContent = content;
    hasOverrideContent = !path.empty();
}

void duin::Script::ClearOverrideContent()
{
    hasOverrideContent = false;
    overridePath.clear();
    overrideContent.clear();
}

// =============================================================================
//  Stage 1: Module initialization
// =============================================================================

void duin::Script::InitModules(std::function<void(void)> initModules)
{
    NEED_ALL_DEFAULT_MODULES;

    if (initModules)
    {
        initModules();
    }
    else
    {
        DN_CORE_INFO("No script modules passed.");
    }

    {
        das::daScriptEnvironment::ensure();
        auto bootAccess = das::make_smart<das::FsFileAccess>();
        std::string projectRoot;
        if (!projectFile.empty())
        {
            const std::string unix = duin::fs::EnsureUnixPath(projectFile);
            const auto slash = unix.find_last_of('/');
            if (slash != std::string::npos)
                projectRoot = unix.substr(0, slash); // dir of project file, not the file path
        }
        bool ok = das::require_dynamic_modules(bootAccess, das::getDasRoot(), projectRoot, {}, tout);
        if (!ok)
            DN_CORE_ERROR("require_dynamic_modules failed — JIT/LLVM mount may be missing.");
    }

    das::Module::Initialize();
    modulesAreInit = true;
    baseModules = libGroup.getModules();
}

// =============================================================================
//  Stage 2: Compile
// =============================================================================

bool duin::Script::Compile()
{
    DN_CORE_INFO("Project file set as <{}>", projectFile);
    DN_CORE_WARN("Compiling script {} ...", scriptPath);

    diagnostics.clear();

    if (!ValidateCompileInputs())
        return false;

    FinishModuleCache();

    std::string error;
    auto fAccess = BuildFileAccess(error);

    das::CodeOfPolicies policies = BuildPolicies();

    ArmModuleCache(policies);

    auto compileStart = std::chrono::steady_clock::now();
    das::ProgramPtr newProgram = das::compileDaScript(scriptPath, fAccess, tout, libGroup, policies);
    auto compileMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - compileStart).count();

    if (!newProgram)
    {
        DN_CORE_ERROR("Compilation returned no program for {} (file missing/unopenable).", scriptPath);
        Diagnostic d;
        d.severity = Diagnostic::Severity::Error;
        d.code = 20605; // missing prerequisite / file not found
        d.message = "could not open source file: " + scriptPath;
        d.file = scriptPath;
        d.line = 1;
        d.column = 1;
        lastCompileError = d.message;
        diagnostics.push_back(d);
        FinishModuleCache();
        return false;
    }

    if (newProgram->failed())
    {
        DN_CORE_FATAL("Compilation failed!");
        for (auto &err : newProgram->errors)
        {
            DN_CORE_FATAL("{}", SafeErrorReport(err));
        }

        lastCompileError.clear();
        for (auto &err : newProgram->errors)
        {
            lastCompileError += SafeErrorReport(err);
            diagnostics.push_back(MakeDiagnostic(err));
        }

        DN_CORE_ERROR("Compilation failed in {}ms.", compileMs);
        FinishModuleCache();
        return false;
    }

    {
        double totalDas = 0.0;
        std::istringstream ss(tout.str());
        std::string line;
        while (std::getline(ss, line))
        {
            const std::string prefix = "compiler took ";
            auto pos = line.find(prefix);
            if (pos == std::string::npos)
                continue;
            try
            {
                totalDas += std::stod(line.substr(pos + prefix.size()));
            }
            catch (...)
            {
            }
        }
        DN_CORE_INFO("Total daslang compile time: {:.6f}s", totalDas);
    }
    DN_CORE_INFO("Compiled {} in {}ms.", scriptPath, compileMs);
    program = newProgram;
    lastCompileError.clear();
    return true;
}

bool duin::Script::ValidateCompileInputs()
{
    auto fileExists = [](const std::string &p) -> bool {
        if (p.empty())
            return false;
        if (FILE *f = std::fopen(p.c_str(), "rb"))
        {
            std::fclose(f);
            return true;
        }
        return false;
    };
    auto failMissing = [&](const std::string &what, const std::string &path) -> bool {
        DN_CORE_ERROR("Cannot compile: {} not found: {}", what, path);
        Diagnostic d;
        d.severity = Diagnostic::Severity::Error;
        d.code = 20605; // missing prerequisite / file not found
        d.message = what + " not found: " + path;
        d.file = path;
        d.line = 1;
        d.column = 1;
        lastCompileError = d.message;
        diagnostics.push_back(d);
        return false;
    };

    if (!projectFile.empty() && !fileExists(projectFile))
        return failMissing("project file", projectFile);

    const bool overrideForScript = hasOverrideContent && overridePath == scriptPath;
    if (!overrideForScript && !fileExists(scriptPath))
        return failMissing("source file", scriptPath);

    return true;
}

das::FileAccessPtr duin::Script::BuildFileAccess(std::string &error)
{
    if (!projectFile.empty())
    {
        das::ModuleGroup projectLibGroup;
        das::ProgramPtr projectProgram =
            das::compileDaScript(projectFile, das::make_smart<das::FsFileAccess>(), tout, projectLibGroup);

        if (!projectProgram)
        {
            error = "could not open project file: " + projectFile;
            return nullptr;
        }
        if (projectProgram->failed())
        {
            error = "project file failed to compile: " + projectFile;
            for (auto &err : projectProgram->errors)
            {
                error += SafeErrorReport(err);
            }
            return nullptr;
        }

        fileAccess = das::make_smart<das::FsFileAccess>(projectFile, projectProgram);
    }
    else
    {
        fileAccess = das::make_smart<das::FsFileAccess>();
    }
    fileAccess->addFsRoot("scripts", "scripts");

    const bool overrideForScript = hasOverrideContent && overridePath == scriptPath;
    if (overrideForScript)
    {
        const uint32_t len = (uint32_t)overrideContent.size();
        char *buf = (char *)das_aligned_alloc16(len + 1);
        std::memcpy(buf, overrideContent.data(), len);
        buf[len] = '\0';
        auto info = das::make_unique<das::TextFileInfo>(buf, len, /*own=*/true);
        fileAccess->setFileInfo(scriptPath, das::move(info));
    }

    return fileAccess;
}

das::CodeOfPolicies duin::Script::BuildPolicies()
{
    das::CodeOfPolicies policies;
    policies.version_2_syntax = true;
    policies.gen2_make_syntax = true;

    policies.log_compile_time = true; // total time at end
    // policies.log_total_compile_time = true;  // detailed breakdown per phase
    // policies.log_module_compile_time = true; // per-module: parse / infer passes / optimize / macros
    
    policies.rtti = true;

    //policies.scoped_stack_allocator = true; // Leave off for debugging

    policies.persistent_heap = true;
    policies.log_gc_time = true;

    #ifndef NDEBUG
    //policies.track_allocations = true;
    #endif

    if (jitEnabled != JitMode::NONE)
    {
        policies.jit_enabled = true;
        switch (jitEnabled)
        {
        case JitMode::EXECUTABLE:
            policies.jit_exe_mode = true;
            break;
        case JitMode::DLL:
            policies.jit_dll_mode = true;
            break;
        case JitMode::DIRECT:
            break;
        default:
            break;
        }
        if (jitNoCache)
        {
            policies.jit_dll_mode = false;
        }
        fileAccess->addExtraModule("just_in_time", das::getDasRoot() + "/daslib/just_in_time.das");
        policies.jit_output_path = jitOutPath;
        policies.dll_search_paths.emplace_back(das::getDasRoot() + "/lib");
#ifdef NDEBUG
        policies.jit_path_to_shared_lib = das::getDasRoot() + "/lib/Release/libDaScriptDyn_runtime.lib";
#else
        policies.jit_path_to_shared_lib = das::getDasRoot() + "/lib/Debug/libDaScriptDyn_runtime.lib";
#endif
    }
    if (enableProfiling)
    {
        policies.profiler = true;
        fileAccess->addExtraModule("profiler", das::getDasRoot() + "/daslib/profiler.das");
    }

    return policies;
}

void duin::Script::ArmModuleCache(const das::CodeOfPolicies &policies)
{
    if (!moduleCacheEnabled || policies.debugger || jitEnabled == JitMode::EXECUTABLE)
        return;

    char exe[4096];
    size_t n = das::getExecutablePathName(exe, sizeof(exe));
    std::string host = n ? std::string(exe, n) : std::string();
    std::string key = das::ModuleFileCache::embeddedHostOptions(policies);
    std::string path = das::ModuleFileCache::defaultPath(scriptPath, host, key);
    if (!moduleCacheDir.empty())
        path = moduleCacheDir + "/" + path.substr(path.find_last_of('/') + 1);

    const bool overrideActive = hasOverrideContent && overridePath == scriptPath;
    auto cache = std::make_unique<das::ModuleFileCache>();
    cache->install(path, overrideActive ? std::string() : path, /*quiet=*/false);
    moduleCaches.push_back(std::move(cache));
    moduleCacheArmed = true;
}

void duin::Script::FinishModuleCache()
{
    if (!moduleCacheArmed)
        return;
    moduleCacheArmed = false;
    auto &c = *moduleCaches.back();
    auto res = c.finish();
    // log res.verdict (clean / partial / fallback + res.cutoffFile, res.cutoffReason),
    // res.wrote / res.wroteBytes, res.saveFailed
    c.readStorage.buffer.clear();
    c.readStorage.buffer.shrink_to_fit();
    c.writeStorage.buffer.clear();
    c.writeStorage.buffer.shrink_to_fit();
    while (moduleCaches.size() > 2)
        moduleCaches.erase(moduleCaches.begin());
}

// --- Compile error reporting helpers ---

std::string duin::Script::SafeErrorReport(const das::Error &err)
{
    std::ostringstream oss;

    oss << "\n";
    oss << "What: " << err.what << "\n";
    oss << "Extra: " << err.extra << "\n";
    oss << "Fixme: " << err.fixme << "\n";

    if (err.at.fileInfo != nullptr)
    {
        try
        {
            oss << "At: " << err.at.describe() << "\n";
        }
        catch (...)
        {
            oss << "At: <describe() threw>\n";
        }
    }
    else
    {
        oss << "At: " << err.at.line << ":" << err.at.column << " <no file>\n";
    }

    oss << "Cerr: " << (int)err.cerr << "\n";

    return oss.str();
}

duin::Diagnostic duin::Script::MakeDiagnostic(const das::Error &err)
{
    Diagnostic d;
    d.severity = Diagnostic::Severity::Error;
    d.code = (int)err.cerr;
    d.message = err.what.c_str();
    d.extra = err.extra.c_str();
    d.fixme = err.fixme.c_str();
    d.line = (int)err.at.line;
    d.column = (int)err.at.column;

    if (err.at.fileInfo != nullptr)
    {
        d.file = err.at.fileInfo->name.c_str();
    }

    return d;
}

// =============================================================================
//  Stage 3: Lint (optional, post-compile)
// =============================================================================

void duin::Script::SetModuleCache(bool enable, const std::string &dir)
{
    moduleCacheEnabled = enable;
    moduleCacheDir = dir;
}

void duin::Script::RunLint(std::vector<Diagnostic> &diags)
{
    if (!program)
        return;
    das::TextWriter tw;
    program->lint(tw, libGroup);
    const std::string output = tw.str();
    if (output.empty())
        return;

    // Each lint line ends with " at <file>:<line>:<col>".
    static const std::regex kLintLine(R"(^(.+) at (.+):(\d+):(\d+)\s*$)");
    std::istringstream ss(output);
    std::string line;
    while (std::getline(ss, line))
    {
        if (line.empty())
            continue;
        std::smatch m;
        Diagnostic d;
        d.severity = Diagnostic::Severity::Warning;
        if (std::regex_match(line, m, kLintLine))
        {
            d.message = m[1].str();
            d.file = m[2].str();
            d.line = std::stoi(m[3].str());
            d.column = std::stoi(m[4].str());
        }
        else
        {
            d.message = line;
        }
        diags.push_back(std::move(d));
    }
}

// =============================================================================
//  Stage 4: Simulate
// =============================================================================

bool duin::Script::SimulateContext()
{
    DN_CORE_INFO("Simulating context for script {}...", scriptPath);
    bool res = false;

    context = std::make_shared<ScriptContext>(
        std::max(program->getContextStackSize(), 512 * 1024)); // For daslang debugger overhead
    context->scriptMemory = std::make_shared<ScriptMemory>();

    program->options.emplace_back("gc", true); // force set garbage collection
    if (!program->simulate(*context.get(), tout))
    {
        DN_CORE_FATAL("Simulation failed!");
        for (auto &err : program->errors)
        {
            DN_CORE_FATAL("{}", SafeErrorReport(err));
        }
        ResetContext();
        scriptReady = false;
        res = false;
    }
    else
    {
        scriptReady = true;
        res = true;
    }
    FinishModuleCache();

    return res;
}

// =============================================================================
//  Stage 5: Invoke
// =============================================================================

das::Func duin::Script::FindFunction(const std::string &func)
{
    if (context)
    {
        return das::Func(context->findFunction(func.c_str()));
    }
    return das::Func();
}

std::expected<void, std::string> duin::Script::VerifyFunction(das::Func fn)
{
    return duin::VerifyFunction(context.get(), fn);
}

std::expected<void, std::string> duin::Script::CallScript(das::Func fn, vec4f *args, void *res)
{
    if (auto verified = VerifyFunction(fn); verified.has_value())
    {
        auto _dasCtx = MakeScriptContextScope(context.get());
        context->evalWithCatch(fn.PTR, args, res);

        if (auto ex = context->getException())
        {
            std::string msg = std::format("Script Exception: \n{}\n", ex);
            context->clearException();
            return std::unexpected<std::string>(std::move(msg));
        }
    }
    else
    {
        return verified;
    }

    return {};
}

std::expected<void, std::string> duin::Script::InvokeVoid(das::Func fn)
{
    if (auto verified = VerifyFunction(fn); verified.has_value())
    {
        auto _dasCtx = MakeScriptContextScope(context.get());
        bool ok = context->runWithCatch([&]() { das::das_invoke_function<void>::invoke(context.get(), nullptr, fn); });

        if (!ok)
        {
            std::string msg;
            if (auto ex = context->getException())
            {
                msg = std::format("Script Exception: \n{}\n", ex);
            }
            else
            {
                msg = "Script Exception: \nUNKNOWN\n";
            }
            context->clearException();
            return std::unexpected<std::string>(std::move(msg));
        }
    }
    else
    {
        return verified;
    }

    return {};
}

std::expected<void, std::string> duin::Script::InvokeWithDelta(das::Func fn, double delta)
{
    if (auto verified = VerifyFunction(fn); verified.has_value())
    {
        auto _dasCtx = MakeScriptContextScope(context.get());
        bool ok =
            context->runWithCatch([&]() { das::das_invoke_function<void>::invoke(context.get(), nullptr, fn, delta); });

        if (!ok)
        {
            std::string msg;
            if (auto ex = context->getException())
            {
                msg = std::format("Script Exception: \n{}\n", ex);
            }
            else
            {
                msg = "Script Exception: \nUNKNOWN\n";
            }
            context->clearException();
            return std::unexpected<std::string>(std::move(msg));
        }
    }
    else
    {
        return verified;
    }

    return {};
}

// =============================================================================
//  Recompile / teardown
// =============================================================================

void duin::Script::ResetToBaseModules(RecompileMode mode)
{
    libGroup.reset();

    if (mode == RecompileMode::RefreshBindings)
    {
        das::Module::Reset(false);
    }

    for (das::Module *m : baseModules)
    {
        libGroup.addModule(m);
    }
}

void duin::Script::ResetScript()
{
    FinishModuleCache();
    ResetContext();
    program.reset();
    fileAccess.reset();
    libGroup = das::ModuleGroup{};
    if (modulesAreInit)
    {
        das::Module::Shutdown();
        modulesAreInit = false;
    }
    moduleCaches.clear();
}

void duin::Script::ResetContext()
{
    context.reset();
    scriptReady = false;
}

// =============================================================================
//  Free functions
// =============================================================================

std::expected<void, std::string> duin::VerifyFunction(das::Context *ctx, das::Func fn)
{
    if (!fn)
    {
        return std::unexpected<std::string>("VerifyFunction: null function handle.");
    }
    if (!ctx)
    {
        return std::unexpected<std::string>("VerifyFunction: null context.");
    }

    // TODO This is a temporary workaround, as it is specific to MSVC++ debug heap fill patterns.
    constexpr uintptr_t kFreedFill = 0xDDDDDDDDDDDDDDDDull;
    if (reinterpret_cast<uintptr_t>(fn.PTR) == kFreedFill)
    {
        return std::unexpected<std::string>(
            "VerifyFunction: function pointer contains freed-memory fill (0xDDDDDDDD...). The owning context was "
            "likely destroyed.");
    }

    const das::SimFunction *begin = ctx->getFunction(0);
    const das::SimFunction *end = begin + ctx->getTotalFunctions();
    if (fn.PTR < begin || fn.PTR >= end)
    {
        return std::unexpected<std::string>(std::format(
            "VerifyFunction: function pointer {:p} is outside the context's function table [{:p}, {:p}).",
            static_cast<const void *>(fn.PTR),
            static_cast<const void *>(begin),
            static_cast<const void *>(end)));
    }

    return {};
}
