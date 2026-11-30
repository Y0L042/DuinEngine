// #define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
// DOCTEST_CONFIG_IMPLEMENT is now defined in Duin/src/Duin/Core/Debug/DNAssert.cpp
// so the doctest runtime lives in Duin.lib. Do not redefine it here.
#define DN_DISABLE_ALL_LOGGING
#include <doctest.h>
#include <iostream>
#include <ctime>
#include <sstream>
#include <corecrt.h>

#include <daScript/daScript.h>
#include <Duin/Script/Script.h>
#include <Duin/Script/GameScript.h>
#include <Duin/Script/ScriptModules.h>
#include <Duin/IO/Filesystem.h>
#include "Perf/PerfHarness.h"

#include <filesystem>
#include <algorithm>
#include <vector>
#include <string>
#include <string_view>
#include <fstream>
#include <memory>
#include <streambuf>
#include <cstdlib>

#define __TESTING__

const char testLogDir[] = "./TestLogs";

enum class RunCtx
{
    ALL,
    CPP,
    DAS,
    PERF
};

void RunScriptTests();

void ParsePerfSettings(int argc, char **argv)
{
    auto &settings = duin::perf::GetPerfSettings();
    for (int i = 1; i < argc; ++i)
    {
        std::string_view arg = argv[i];
        if (arg.starts_with("--perf-duration="))
            settings.soakSeconds = std::stod(std::string(arg.substr(16)));
        else if (arg.starts_with("--perf-window="))
            settings.windowSeconds = std::stod(std::string(arg.substr(14)));
    }
}

bool HasExternalTestSelection(int argc, char **argv)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string_view arg = argv[i];
        if (arg.starts_with("-") && !arg.starts_with("--perf-"))
            return true;
    }
    return false;
}

std::string getTimestampedFilename()
{
    std::time_t now = std::time(nullptr);
    std::tm *local = std::localtime(&now);
    std::ostringstream oss;
    oss << testLogDir << "/test_log_";
    oss << (1900 + local->tm_year) << "-" << (1 + local->tm_mon) << "-" << local->tm_mday << "_" << local->tm_hour
        << "-" << local->tm_min << "-" << local->tm_sec << ".log";
    return oss.str();
}

class TeeBuf : public std::streambuf
{
  public:
    TeeBuf(std::streambuf *console, std::streambuf *file) : console_(console), file_(file)
    {
    }

  protected:
    int overflow(int c) override
    {
        if (c == traits_type::eof())
            return traits_type::not_eof(c);
        const char ch = traits_type::to_char_type(c);
        const bool ok = console_->sputc(ch) != traits_type::eof() && file_->sputc(ch) != traits_type::eof();
        if (ch == '\n')
            file_->pubsync();
        return ok ? c : traits_type::eof();
    }

    std::streamsize xsputn(const char *s, std::streamsize n) override
    {
        console_->sputn(s, n);
        file_->sputn(s, n);
        if (std::char_traits<char>::find(s, static_cast<size_t>(n), '\n'))
            file_->pubsync();
        return n;
    }

    int sync() override
    {
        const int a = console_->pubsync();
        const int b = file_->pubsync();
        return (a == 0 && b == 0) ? 0 : -1;
    }

  private:
    std::streambuf *console_;
    std::streambuf *file_;
};

struct TestLogTee
{
    std::ofstream file;
    std::streambuf *coutOriginal = nullptr;
    std::streambuf *cerrOriginal = nullptr;
    std::unique_ptr<TeeBuf> coutTee;
    std::unique_ptr<TeeBuf> cerrTee;
};

TestLogTee *g_testLogTee = nullptr;

void RestoreTestLog()
{
    if (!g_testLogTee)
        return;
    std::cout.flush();
    std::cerr.flush();
    std::cout.rdbuf(g_testLogTee->coutOriginal);
    std::cerr.rdbuf(g_testLogTee->cerrOriginal);
    g_testLogTee->file.flush();
}

void InstallTestLog()
{
    std::filesystem::create_directories(testLogDir);
    const std::string path = getTimestampedFilename();

    g_testLogTee = new TestLogTee();
    g_testLogTee->file.open(path, std::ios::out | std::ios::trunc);
    if (!g_testLogTee->file.is_open())
    {
        std::cerr << "Could not open test log " << path << "\n";
        return;
    }

    g_testLogTee->coutOriginal = std::cout.rdbuf();
    g_testLogTee->cerrOriginal = std::cerr.rdbuf();
    g_testLogTee->coutTee = std::make_unique<TeeBuf>(g_testLogTee->coutOriginal, g_testLogTee->file.rdbuf());
    g_testLogTee->cerrTee = std::make_unique<TeeBuf>(g_testLogTee->cerrOriginal, g_testLogTee->file.rdbuf());
    std::cout.rdbuf(g_testLogTee->coutTee.get());
    std::cerr.rdbuf(g_testLogTee->cerrTee.get());
    std::atexit(RestoreTestLog);

    std::cout << "Test log: " << std::filesystem::absolute(path).string() << "\n";
}

int main(int argc, char **argv)
{
    int res = 0;

    RunCtx runCtx = RunCtx::ALL;

    duin::SetAssertsFatal(false);

    InstallTestLog();


    if (argc > 1)
    {
        const char *runContext = argv[1];
        if (strcmp(runContext, "CPP") == 0)
        {
            runCtx = RunCtx::CPP;
        }
        else if (strcmp(runContext, "DAS") == 0)
        {
            runCtx = RunCtx::DAS;
        }
        else if (strcmp(runContext, "ALL") == 0)
        {
            runCtx = RunCtx::ALL;
        }
        else if (strcmp(runContext, "PERF") == 0)
        {
            runCtx = RunCtx::PERF;
        }

    }

    ParsePerfSettings(argc, argv);
  
    // OVERRIDE
    //runCtx = RunCtx::PERF;

    if (runCtx == RunCtx::ALL || runCtx == RunCtx::CPP || runCtx == RunCtx::PERF)
    {
        doctest::Context ctx;
        ctx.setOption("abort-after", 50);
        ctx.setOption("no-breaks", true);
        if (runCtx == RunCtx::PERF)
            ctx.setOption("test-suite", "Perf*");
        else if (!HasExternalTestSelection(argc, argv))
            ctx.setOption("test-suite-exclude", "Perf*");
        ctx.applyCommandLine(argc, argv);

        // Run the tests
        res = ctx.run();

        if (ctx.shouldExit())
        {
            return res;
        }
    }

    if (runCtx == RunCtx::ALL || runCtx == RunCtx::DAS)
    {
        RunScriptTests();
        if (res != 0)
            return res;
    }

    return res;
}

void RunScriptTests()
{
    namespace fs = std::filesystem;

    std::string scriptsDir = "./scripts";
    if (!fs::is_directory(scriptsDir))
    {
        std::string basePath = duin::fs::GetBasePath();
        if (!duin::fs::IsPathInvalid(basePath) && fs::is_directory(basePath + "scripts"))
        {
            scriptsDir = basePath + "scripts";
        }
    }

    duin::Script script;
    // Resolved at runtime so the test runner works from any working directory
    script.SetDasRoot();
    script.SetProjectFile(duin::fs::FindProjectFile(scriptsDir));
    script.InitModules([]() {
        NEED_MODULE(Module_flecs);
        NEED_MODULE(Module_dasIMGUI);
        NEED_MODULE(Module_LiveHost);

        NEED_MODULE(Module_DnLog);
        NEED_MODULE(Module_DnRenderer);
        NEED_MODULE(Module_DnCamera);
        NEED_MODULE(Module_DnGameObject);
        NEED_MODULE(Module_DnECS);
        NEED_MODULE(Module_DnPipeline);
        NEED_MODULE(Module_DnSceneBuilder);
        NEED_MODULE(Module_DnInput);
        NEED_MODULE(Module_DnPhysicsServer);
        NEED_MODULE(Module_DnCharacterBody);
        NEED_MODULE(Module_DnApplication);
        NEED_MODULE(Module_DnFilesystem);
        NEED_MODULE(Module_DnUUID);
        NEED_MODULE(Module_DnAssetManager);
        NEED_MODULE(Module_DnModel);
    });

    script.SetScriptPath(scriptsDir + "/dn_test_runner.das");
    if (!script.Compile() || !script.SimulateContext())
    {
        std::cout << "DAS test runner failed to compile\n";
        for (const auto &d : script.GetDiagnostics())
            std::cout << "  " << d.file << ":" << d.line << ": " << d.message << "\n";
        std::exit(1);
    }

    das::Func runFile = script.FindFunction("dn_run_test_file");
    das::Func finish = script.FindFunction("dn_finish_tests");
    if (!runFile || !finish)
    {
        std::cout << "DAS test runner is missing dn_run_test_file or dn_finish_tests\n";
        std::exit(1);
    }

    const std::string project = duin::fs::FindProjectFile(scriptsDir);

    std::vector<std::string> testFiles;
    for (const auto &entry : fs::recursive_directory_iterator(scriptsDir))
    {
        if (entry.path().extension() != ".das" || !entry.path().stem().string().starts_with("Test_"))
            continue;
        testFiles.push_back(entry.path().generic_string());
    }
    std::sort(testFiles.begin(), testFiles.end());

    int failedFiles = 0;
    for (const auto &path : testFiles)
    {
        std::cout << "\n=== " << path << " ===\n";
        vec4f args[2] = {das::cast<const char *>::from(path.c_str()), das::cast<const char *>::from(project.c_str())};
        if (auto res = script.CallScript(runFile, args); !res)
        {
            std::cout << res.error();
            ++failedFiles;
        }
    }

    auto finished = script.InvokeVoid(finish);
    script.ResetScript();

    if (!finished || failedFiles > 0)
        std::exit(1);
}
