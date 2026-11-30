#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

namespace duin::perf
{

struct BenchmarkStats
{
    std::string name;
    std::size_t samples = 0;
    std::size_t opsPerSample = 0;
    std::size_t itemsPerOp = 1;
    double minNs = 0.0;
    double medianNs = 0.0;
    double meanNs = 0.0;
    double maxNs = 0.0;
    double stddevNs = 0.0;
};

struct BenchmarkConfig
{
    std::size_t samples = 30;
    std::size_t warmupSamples = 3;
    std::size_t opsPerSample = 1;
    std::size_t itemsPerOp = 1;
};

struct PerfSettings
{
    double soakSeconds = 5.0;
    double windowSeconds = 1.0;
};

struct SoakStats
{
    std::string name;
    std::size_t windows = 0;
    std::size_t totalOps = 0;
    double totalSeconds = 0.0;
    double firstWindowNsPerOp = 0.0;
    double lastWindowNsPerOp = 0.0;
    double worstWindowNsPerOp = 0.0;
};

struct LoadStats
{
    std::string name;
    std::size_t ops = 0;
    double totalMs = 0.0;
    double nsPerOp = 0.0;
};

class PerfLog
{
  public:
    PerfLog(const std::filesystem::path &directory, const std::string &suite);
    ~PerfLog();

    PerfLog(const PerfLog &) = delete;
    PerfLog &operator=(const PerfLog &) = delete;

    void Section(const std::string &title);
    void LoadSection(const std::string &title);
    void SoakSection(const std::string &title);
    void Note(const std::string &text);
    void Record(const BenchmarkStats &stats);
    void Record(const LoadStats &stats);
    void RecordWindow(std::size_t window, std::size_t ops, double nsPerOp, std::size_t privateBytes);
    void Record(const SoakStats &stats);

    const std::filesystem::path &GetPath() const;

  private:
    std::string suite_;
    std::filesystem::path path_;
    std::ofstream file_;
    std::chrono::steady_clock::time_point start_;

    void WriteHeader();
    void WriteLine(const std::string &line);
};

PerfSettings &GetPerfSettings();

PerfLog &GetPerfLog(const std::string &suite);

void Consume(std::int64_t value);

std::size_t ProcessPrivateBytes();

BenchmarkStats RunBenchmark(
    const std::string &name, const BenchmarkConfig &config, const std::function<void()> &setup,
    const std::function<void()> &body, const std::function<void()> &teardown = {});

BenchmarkStats RunAndRecord(
    PerfLog &log, const std::string &name, const BenchmarkConfig &config, const std::function<void()> &setup,
    const std::function<void()> &body, const std::function<void()> &teardown = {});

LoadStats RunLoad(PerfLog &log, const std::string &name, std::size_t ops, const std::function<void()> &body);

SoakStats RunSoak(PerfLog &log, const std::string &name, const std::function<std::size_t()> &step);

struct LiveCounter
{
    static inline std::int64_t live = 0;
};

struct LiveToken
{
    LiveToken()
    {
        ++LiveCounter::live;
    }
    LiveToken(const LiveToken &)
    {
        ++LiveCounter::live;
    }
    LiveToken(LiveToken &&) noexcept
    {
        ++LiveCounter::live;
    }
    LiveToken &operator=(const LiveToken &) = default;
    LiveToken &operator=(LiveToken &&) noexcept = default;
    ~LiveToken()
    {
        --LiveCounter::live;
    }
};

} // namespace duin::perf
