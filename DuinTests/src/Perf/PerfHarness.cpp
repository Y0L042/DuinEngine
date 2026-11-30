#include "PerfHarness.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <format>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace duin::perf
{

namespace
{

volatile std::int64_t g_sink = 0;

constexpr int kNameWidth = 58;

std::string MakeTimestamp(const char *dateTimeSep)
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm *local = std::localtime(&t);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    return std::format(
        "{:04}-{:02}-{:02}{}{:02}-{:02}-{:02}-{:03}",
        1900 + local->tm_year,
        1 + local->tm_mon,
        local->tm_mday,
        dateTimeSep,
        local->tm_hour,
        local->tm_min,
        local->tm_sec,
        ms);
}

std::filesystem::path MakeUniqueLogPath(const std::filesystem::path &directory, const std::string &prefix)
{
    std::filesystem::create_directories(directory);
    std::string stamp = MakeTimestamp("_");
    std::filesystem::path path = directory / std::format("{}_{}.log", prefix, stamp);
    for (int i = 1; std::filesystem::exists(path); ++i)
    {
        path = directory / std::format("{}_{}_{}.log", prefix, stamp, i);
    }
    return path;
}

const char *BuildConfigName()
{
#if defined(DN_DEBUG)
    return "Debug";
#elif defined(DN_RELEASE)
    return "Release";
#elif defined(DN_DIST)
    return "Dist";
#elif defined(DN_ARCHIVE)
    return "Archive";
#else
    return "Unknown";
#endif
}

std::string CompilerName()
{
#if defined(__clang__)
    return std::format("Clang {}.{}.{}", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(_MSC_VER)
    return std::format("MSVC {}", _MSC_FULL_VER);
#elif defined(__GNUC__)
    return std::format("GCC {}.{}.{}", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#else
    return "Unknown";
#endif
}

BenchmarkStats ComputeStats(const std::string &name, const BenchmarkConfig &config, std::vector<double> nsPerOp)
{
    BenchmarkStats stats;
    stats.name = name;
    stats.samples = nsPerOp.size();
    stats.opsPerSample = config.opsPerSample;
    stats.itemsPerOp = config.itemsPerOp;
    if (nsPerOp.empty())
        return stats;

    std::sort(nsPerOp.begin(), nsPerOp.end());
    size_t n = nsPerOp.size();
    stats.minNs = nsPerOp.front();
    stats.maxNs = nsPerOp.back();
    stats.medianNs = (n % 2 == 1) ? nsPerOp[n / 2] : (nsPerOp[n / 2 - 1] + nsPerOp[n / 2]) * 0.5;
    stats.meanNs = std::accumulate(nsPerOp.begin(), nsPerOp.end(), 0.0) / static_cast<double>(n);

    double variance = 0.0;
    for (double v : nsPerOp)
        variance += (v - stats.meanNs) * (v - stats.meanNs);
    stats.stddevNs = std::sqrt(variance / static_cast<double>(n));
    return stats;
}

double ToMiB(std::size_t bytes)
{
    return static_cast<double>(bytes) / (1024.0 * 1024.0);
}

} // namespace

void Consume(std::int64_t value)
{
    g_sink = value;
}

std::size_t ProcessPrivateBytes()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (K32GetProcessMemoryInfo(
            GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters), sizeof(counters)))
        return static_cast<std::size_t>(counters.PrivateUsage);
#endif
    return 0;
}

PerfSettings &GetPerfSettings()
{
    static PerfSettings settings;
    return settings;
}

PerfLog &GetPerfLog(const std::string &suite)
{
    static std::map<std::string, std::unique_ptr<PerfLog>> logs;
    auto it = logs.find(suite);
    if (it == logs.end())
        it = logs.emplace(suite, std::make_unique<PerfLog>("../../../BenchmarkLogs", suite)).first;
    return *it->second;
}

PerfLog::PerfLog(const std::filesystem::path &directory, const std::string &suite)
    : suite_(suite), path_(MakeUniqueLogPath(directory, "perf_" + suite)),
      file_(path_, std::ios::out | std::ios::trunc), start_(std::chrono::steady_clock::now())
{
    WriteHeader();
}

PerfLog::~PerfLog()
{
    auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
    WriteLine("");
    WriteLine(std::format("Finished in {:.3f} s", elapsed));
}

void PerfLog::Section(const std::string &title)
{
    WriteLine("");
    WriteLine(std::format("== {} ==", title));
    WriteLine(
        std::format(
            "{:<{}} {:>8} {:>8} {:>12} {:>12} {:>12} {:>12} {:>10} {:>11} {:>14}",
            "Benchmark",
            kNameWidth,
            "samples",
            "ops",
            "min",
            "median",
            "mean",
            "max",
            "stddev",
            "ns/item",
            "ops/s(median)"));
    WriteLine(std::string(kNameWidth + 8 + 8 + 12 * 4 + 10 + 11 + 14 + 9, '-'));
}

void PerfLog::LoadSection(const std::string &title)
{
    WriteLine("");
    WriteLine(std::format("== {} ==", title));
    WriteLine(std::format("{:<{}} {:>14} {:>12} {:>12} {:>14}", "Load", kNameWidth, "ops", "total ms", "ns/op", "ops/s"));
    WriteLine(std::string(kNameWidth + 14 + 12 + 12 + 14 + 4, '-'));
}

void PerfLog::SoakSection(const std::string &title)
{
    WriteLine("");
    WriteLine(std::format("== {} ==", title));
    WriteLine(
        std::format(
            "  soak {:.1f} s, window {:.1f} s", GetPerfSettings().soakSeconds, GetPerfSettings().windowSeconds));
}

void PerfLog::Note(const std::string &text)
{
    WriteLine(std::format("  # {}", text));
}

void PerfLog::Record(const BenchmarkStats &stats)
{
    double nsPerItem = stats.medianNs / static_cast<double>(std::max<size_t>(stats.itemsPerOp, 1));
    double opsPerSec = stats.medianNs > 0.0 ? 1e9 / stats.medianNs : 0.0;
    WriteLine(
        std::format(
            "{:<{}} {:>8} {:>8} {:>12.2f} {:>12.2f} {:>12.2f} {:>12.2f} {:>10.2f} {:>11.3f} {:>14.0f}",
            stats.name,
            kNameWidth,
            stats.samples,
            stats.opsPerSample,
            stats.minNs,
            stats.medianNs,
            stats.meanNs,
            stats.maxNs,
            stats.stddevNs,
            nsPerItem,
            opsPerSec));
}

void PerfLog::Record(const LoadStats &stats)
{
    double opsPerSec = stats.nsPerOp > 0.0 ? 1e9 / stats.nsPerOp : 0.0;
    WriteLine(
        std::format(
            "{:<{}} {:>14} {:>12.2f} {:>12.2f} {:>14.0f}",
            stats.name,
            kNameWidth,
            stats.ops,
            stats.totalMs,
            stats.nsPerOp,
            opsPerSec));
}

void PerfLog::RecordWindow(std::size_t window, std::size_t ops, double nsPerOp, std::size_t privateBytes)
{
    WriteLine(
        std::format(
            "    window {:>4} {:>14} ops {:>12.2f} ns/op {:>10.1f} MiB private", window, ops, nsPerOp, ToMiB(privateBytes)));
}

void PerfLog::Record(const SoakStats &stats)
{
    double drift = stats.firstWindowNsPerOp > 0.0 ? stats.lastWindowNsPerOp / stats.firstWindowNsPerOp : 0.0;
    WriteLine(
        std::format(
            "  {} : {} windows, {} ops in {:.2f} s, first {:.2f} / last {:.2f} / worst {:.2f} ns/op, drift x{:.3f}",
            stats.name,
            stats.windows,
            stats.totalOps,
            stats.totalSeconds,
            stats.firstWindowNsPerOp,
            stats.lastWindowNsPerOp,
            stats.worstWindowNsPerOp,
            drift));
}

const std::filesystem::path &PerfLog::GetPath() const
{
    return path_;
}

void PerfLog::WriteHeader()
{
    WriteLine(std::format("Duin Perf: {}", suite_));
    WriteLine(std::format("Started:  {}", MakeTimestamp(" ")));
    WriteLine(std::format("Build:    {}", BuildConfigName()));
    WriteLine(std::format("Compiler: {}", CompilerName()));
    WriteLine(std::format("Log file: {}", std::filesystem::absolute(path_).string()));
    WriteLine("Benchmark timings are nanoseconds per op across samples. ns/item = median / items per op.");
}

void PerfLog::WriteLine(const std::string &line)
{
    std::cout << line << '\n';
    if (file_.is_open())
    {
        file_ << line << '\n';
        file_.flush();
    }
}

BenchmarkStats RunBenchmark(
    const std::string &name, const BenchmarkConfig &config, const std::function<void()> &setup,
    const std::function<void()> &body, const std::function<void()> &teardown)
{
    using Clock = std::chrono::steady_clock;

    std::vector<double> nsPerOp;
    nsPerOp.reserve(config.samples);

    size_t total = config.warmupSamples + config.samples;
    for (size_t i = 0; i < total; ++i)
    {
        if (setup)
            setup();

        auto begin = Clock::now();
        body();
        auto end = Clock::now();

        if (teardown)
            teardown();

        if (i >= config.warmupSamples)
        {
            double ns = std::chrono::duration<double, std::nano>(end - begin).count();
            nsPerOp.push_back(ns / static_cast<double>(std::max<size_t>(config.opsPerSample, 1)));
        }
    }

    return ComputeStats(name, config, std::move(nsPerOp));
}

BenchmarkStats RunAndRecord(
    PerfLog &log, const std::string &name, const BenchmarkConfig &config, const std::function<void()> &setup,
    const std::function<void()> &body, const std::function<void()> &teardown)
{
    BenchmarkStats stats = RunBenchmark(name, config, setup, body, teardown);
    log.Record(stats);
    return stats;
}

LoadStats RunLoad(PerfLog &log, const std::string &name, std::size_t ops, const std::function<void()> &body)
{
    using Clock = std::chrono::steady_clock;

    auto begin = Clock::now();
    body();
    auto end = Clock::now();

    LoadStats stats;
    stats.name = name;
    stats.ops = ops;
    double ns = std::chrono::duration<double, std::nano>(end - begin).count();
    stats.totalMs = ns / 1e6;
    stats.nsPerOp = ns / static_cast<double>(std::max<size_t>(ops, 1));
    log.Record(stats);
    return stats;
}

SoakStats RunSoak(PerfLog &log, const std::string &name, const std::function<std::size_t()> &step)
{
    using Clock = std::chrono::steady_clock;
    using Seconds = std::chrono::duration<double>;

    const PerfSettings &settings = GetPerfSettings();
    const auto soakDuration = Seconds((std::max)(settings.soakSeconds, 0.0));
    const auto windowDuration = Seconds((std::max)(settings.windowSeconds, 0.01));

    SoakStats stats;
    stats.name = name;

    log.Note(name);

    const auto start = Clock::now();
    auto windowStart = start;
    std::size_t windowOps = 0;

    auto closeWindow = [&](Clock::time_point now) {
        double ns = std::chrono::duration<double, std::nano>(now - windowStart).count();
        double nsPerOp = ns / static_cast<double>(std::max<size_t>(windowOps, 1));
        ++stats.windows;
        if (stats.windows == 1)
            stats.firstWindowNsPerOp = nsPerOp;
        stats.lastWindowNsPerOp = nsPerOp;
        stats.worstWindowNsPerOp = (std::max)(stats.worstWindowNsPerOp, nsPerOp);
        log.RecordWindow(stats.windows, windowOps, nsPerOp, ProcessPrivateBytes());
        windowStart = now;
        windowOps = 0;
    };

    while (true)
    {
        std::size_t ops = step();
        windowOps += ops;
        stats.totalOps += ops;

        auto now = Clock::now();
        if (now - windowStart >= windowDuration)
            closeWindow(now);
        if (now - start >= soakDuration)
        {
            if (windowOps > 0)
                closeWindow(now);
            stats.totalSeconds = Seconds(now - start).count();
            break;
        }
    }

    log.Record(stats);
    return stats;
}

} // namespace duin::perf
