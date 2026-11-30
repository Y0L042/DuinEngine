#include "Perf/PerfHarness.h"

#include <doctest.h>
#include <Duin/Core/Signals/Signal.h>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace PerfSignal
{

using namespace duin::perf;

constexpr std::array<size_t, 4> kListenerCounts = {1, 10, 100, 1000};
constexpr std::array<size_t, 5> kEmitListenerCounts = {0, 1, 10, 100, 1000};
constexpr size_t kTargetCallsPerSample = 200000;

size_t EmitsFor(size_t listeners)
{
    return std::max<size_t>(1000, kTargetCallsPerSample / std::max<size_t>(listeners, 1));
}

constexpr std::array<size_t, 2> kFanOutListenerCounts = {10000, 100000};
constexpr size_t kFanOutEmits = 100;
constexpr std::array<size_t, 3> kScopedChurnCounts = {1000, 10000, 25000};
constexpr std::array<size_t, 3> kStormCounts = {1000, 5000, 20000};
constexpr size_t kChurnSignals = 256;
constexpr size_t kChurnCap = 64;
constexpr size_t kChurnOpsPerStep = 256;

struct ChurnSlot
{
    duin::Signal<int> sig;
    std::vector<duin::UUID> plain;
    std::vector<std::shared_ptr<duin::ScopedConnection>> scoped;
};

struct LargePayload
{
    std::array<std::int64_t, 16> values{};
};

TEST_SUITE("PerfSignal")
{

    TEST_CASE("PerfSignal: micro construction")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Construction / destruction");

        constexpr size_t count = 10000;
        RunAndRecord(log, "Signal<int> construct+destroy", {.samples = 30, .opsPerSample = count}, nullptr, [&] {
            std::int64_t acc = 0;
            for (size_t i = 0; i < count; ++i)
            {
                duin::Signal<int> sig;
                acc += static_cast<std::int64_t>(sig.GetListenerCount());
            }
            Consume(acc);
        });

        RunAndRecord(log, "Signal<int> move-construct", {.samples = 30, .opsPerSample = count}, nullptr, [&] {
            std::int64_t acc = 0;
            for (size_t i = 0; i < count; ++i)
            {
                duin::Signal<int> a;
                duin::Signal<int> b(std::move(a));
                acc += static_cast<std::int64_t>(b.GetListenerCount());
            }
            Consume(acc);
        });
    }

    TEST_CASE("PerfSignal: micro connect")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Connect");

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::int64_t counter = 0;
            RunAndRecord(
                log,
                std::format("Connect x{}", n),
                {.samples = 50, .opsPerSample = n},
                [&] { sig = std::make_unique<duin::Signal<int>>(); },
                [&] {
                    for (size_t i = 0; i < n; ++i)
                        sig->Connect([&counter](int v) { counter += v; });
                },
                [&] {
                    CHECK(sig->GetListenerCount() == n);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<std::shared_ptr<duin::ScopedConnection>> conns;
            std::int64_t counter = 0;
            RunAndRecord(
                log,
                std::format("ConnectScoped x{}", n),
                {.samples = 50, .opsPerSample = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    conns.clear();
                    conns.reserve(n);
                },
                [&] {
                    for (size_t i = 0; i < n; ++i)
                        conns.push_back(sig->ConnectScoped([&counter](int v) { counter += v; }));
                },
                [&] {
                    CHECK(sig->GetListenerCount() == n);
                    conns.clear();
                    sig.reset();
                });
        }
    }

    TEST_CASE("PerfSignal: micro emit")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Emit");
        log.Note("ns/item = time per listener invocation");

        for (size_t n : kEmitListenerCounts)
        {
            size_t emits = EmitsFor(n);
            duin::Signal<int> sig;
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&counter](int v) { counter += v; });

            RunAndRecord(
                log,
                std::format("Emit<int> listeners={}", n),
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = std::max<size_t>(n, 1)},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(static_cast<int>(e));
                    Consume(counter);
                });
        }

        for (size_t n : kEmitListenerCounts)
        {
            size_t emits = EmitsFor(n);
            std::vector<std::function<void(int)>> raw;
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                raw.emplace_back([&counter](int v) { counter += v; });

            RunAndRecord(
                log,
                std::format("Baseline vector<function> listeners={}", n),
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = std::max<size_t>(n, 1)},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        for (auto &fn : raw)
                            fn(static_cast<int>(e));
                    Consume(counter);
                });
        }

        for (size_t n : kListenerCounts)
        {
            size_t emits = EmitsFor(n);
            duin::Signal<int> sig;
            std::vector<std::shared_ptr<duin::ScopedConnection>> conns;
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                conns.push_back(sig.ConnectScoped([&counter](int v) { counter += v; }));

            RunAndRecord(
                log,
                std::format("Emit<int> scoped listeners={}", n),
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = n},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(static_cast<int>(e));
                    Consume(counter);
                });
        }
    }

    TEST_CASE("PerfSignal: micro emit argument types")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Emit argument types (100 listeners)");

        constexpr size_t n = 100;
        size_t emits = EmitsFor(n);
        const std::string payload(64, 'x');

        {
            duin::Signal<std::string> sig;
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&counter](std::string s) { counter += static_cast<std::int64_t>(s.size()); });

            RunAndRecord(
                log,
                "Emit<std::string> (by value, 64 chars)",
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = n},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(payload);
                    Consume(counter);
                });
        }

        {
            duin::Signal<const std::string &> sig;
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&counter](const std::string &s) { counter += static_cast<std::int64_t>(s.size()); });

            RunAndRecord(
                log,
                "Emit<const std::string&> (64 chars)",
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = n},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(payload);
                    Consume(counter);
                });
        }

        {
            duin::Signal<LargePayload> sig;
            LargePayload big;
            big.values.fill(1);
            std::int64_t counter = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&counter](LargePayload p) { counter += p.values[0]; });

            RunAndRecord(
                log,
                "Emit<LargePayload> (128 bytes, by value)",
                {.samples = 30, .opsPerSample = emits, .itemsPerOp = n},
                nullptr,
                [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(big);
                    Consume(counter);
                });
        }

        {
            duin::Signal<int, float, double> sig;
            double counter = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&counter](int a, float b, double c) { counter += a + b + c; });

            RunAndRecord(
                log, "Emit<int, float, double>", {.samples = 30, .opsPerSample = emits, .itemsPerOp = n}, nullptr, [&] {
                    for (size_t e = 0; e < emits; ++e)
                        sig.Emit(static_cast<int>(e), 1.0f, 2.0);
                    Consume(static_cast<std::int64_t>(counter));
                });
        }
    }

    TEST_CASE("PerfSignal: micro disconnect")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Disconnect");

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<duin::UUID> ids;
            RunAndRecord(
                log,
                std::format("Disconnect(UUID) front-to-back x{}", n),
                {.samples = 30, .opsPerSample = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    ids.clear();
                    for (size_t i = 0; i < n; ++i)
                        ids.push_back(sig->Connect([](int) {}));
                },
                [&] {
                    for (auto &id : ids)
                        sig->Disconnect(id);
                },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<duin::UUID> ids;
            RunAndRecord(
                log,
                std::format("Disconnect(UUID) back-to-front x{}", n),
                {.samples = 30, .opsPerSample = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    ids.clear();
                    for (size_t i = 0; i < n; ++i)
                        ids.push_back(sig->Connect([](int) {}));
                },
                [&] {
                    for (auto it = ids.rbegin(); it != ids.rend(); ++it)
                        sig->Disconnect(*it);
                },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<std::shared_ptr<duin::ScopedConnection>> conns;
            RunAndRecord(
                log,
                std::format("ScopedConnection release (shared_ptr reset) x{}", n),
                {.samples = 30, .opsPerSample = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    conns.clear();
                    for (size_t i = 0; i < n; ++i)
                        conns.push_back(sig->ConnectScoped([](int) {}));
                },
                [&] { conns.clear(); },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            RunAndRecord(
                log,
                std::format("DisconnectAll listeners={}", n),
                {.samples = 30, .opsPerSample = 1, .itemsPerOp = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    for (size_t i = 0; i < n; ++i)
                        sig->Connect([](int) {});
                },
                [&] { sig->DisconnectAll(); },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<std::shared_ptr<duin::ScopedConnection>> conns;
            RunAndRecord(
                log,
                std::format("Signal destroy with scoped listeners={}", n),
                {.samples = 30, .opsPerSample = 1, .itemsPerOp = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    conns.clear();
                    for (size_t i = 0; i < n; ++i)
                        conns.push_back(sig->ConnectScoped([](int) {}));
                },
                [&] { sig.reset(); },
                [&] { conns.clear(); });
        }
    }

    TEST_CASE("PerfSignal: micro disconnect during emit")
    {
        auto &log = GetPerfLog("Signal");
        log.Section("Disconnect during emit");
        log.Note("Each listener disconnects itself while the signal is emitting (deferred erase queue)");

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            std::vector<duin::UUID> ids;
            RunAndRecord(
                log,
                std::format("Emit with self-disconnect listeners={}", n),
                {.samples = 30, .opsPerSample = 1, .itemsPerOp = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    ids.assign(n, duin::UUID::INVALID);
                    for (size_t i = 0; i < n; ++i)
                    {
                        duin::Signal<int> *raw = sig.get();
                        ids[i] = sig->Connect([raw, &ids, i](int) { raw->Disconnect(ids[i]); });
                    }
                },
                [&] { sig->Emit(0); },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }

        for (size_t n : kListenerCounts)
        {
            std::unique_ptr<duin::Signal<int>> sig;
            RunAndRecord(
                log,
                std::format("Emit with DisconnectAll in first listener, listeners={}", n),
                {.samples = 30, .opsPerSample = 1, .itemsPerOp = n},
                [&] {
                    sig = std::make_unique<duin::Signal<int>>();
                    duin::Signal<int> *raw = sig.get();
                    sig->Connect([raw](int) { raw->DisconnectAll(); });
                    for (size_t i = 1; i < n; ++i)
                        sig->Connect([](int) {});
                },
                [&] { sig->Emit(0); },
                [&] {
                    CHECK(sig->GetListenerCount() == 0);
                    sig.reset();
                });
        }
    }

    TEST_CASE("PerfSignal: load fan-out")
    {
        auto &log = GetPerfLog("Signal");
        log.LoadSection("Load: fan-out (one signal, many listeners)");

        for (size_t n : kFanOutListenerCounts)
        {
            duin::Signal<int> sig;
            std::int64_t calls = 0;
            for (size_t i = 0; i < n; ++i)
                sig.Connect([&calls](int) { ++calls; });

            RunLoad(log, std::format("Emit x{} listeners={}", kFanOutEmits, n), kFanOutEmits * n, [&] {
                for (size_t e = 0; e < kFanOutEmits; ++e)
                    sig.Emit(static_cast<int>(e));
            });

            CHECK(calls == static_cast<std::int64_t>(kFanOutEmits * n));
            CHECK(sig.GetListenerCount() == n);
        }
    }

    TEST_CASE("PerfSignal: load many signals")
    {
        auto &log = GetPerfLog("Signal");
        log.LoadSection("Load: many signals emitted per frame");

        constexpr size_t signalCount = 10000;
        constexpr size_t listenersPerSignal = 8;
        constexpr size_t frames = 100;

        std::vector<duin::Signal<int>> signals(signalCount);
        std::int64_t calls = 0;

        RunLoad(
            log,
            std::format("Connect {} signals x {} listeners", signalCount, listenersPerSignal),
            signalCount * listenersPerSignal,
            [&] {
                for (auto &sig : signals)
                    for (size_t l = 0; l < listenersPerSignal; ++l)
                        sig.Connect([&calls](int) { ++calls; });
            });

        RunLoad(
            log, std::format("Emit all signals x {} frames", frames), signalCount * listenersPerSignal * frames, [&] {
                for (size_t f = 0; f < frames; ++f)
                    for (auto &sig : signals)
                        sig.Emit(static_cast<int>(f));
            });

        CHECK(calls == static_cast<std::int64_t>(signalCount * listenersPerSignal * frames));

        size_t mismatched = 0;
        for (auto &sig : signals)
            mismatched += sig.GetListenerCount() != listenersPerSignal ? 1 : 0;
        CHECK(mismatched == 0);
    }

    TEST_CASE("PerfSignal: load scoped churn")
    {
        auto &log = GetPerfLog("Signal");
        log.LoadSection("Load: scoped connection churn");
        log.Note("Each scoped disconnect scans the connection lists, so cost grows with n^2");

        for (size_t n : kScopedChurnCounts)
        {
            const std::int64_t liveBefore = LiveCounter::live;
            duin::Signal<int> sig;
            std::vector<std::shared_ptr<duin::ScopedConnection>> conns;
            conns.reserve(n);
            std::int64_t calls = 0;

            RunLoad(log, std::format("ConnectScoped x{} (LiveToken capture)", n), n, [&] {
                for (size_t i = 0; i < n; ++i)
                    conns.push_back(sig.ConnectScoped([&calls, token = LiveToken{}](int) { ++calls; }));
            });
            CHECK(sig.GetListenerCount() == n);
            CHECK(LiveCounter::live - liveBefore == static_cast<std::int64_t>(n));

            RunLoad(log, std::format("Emit once, listeners={}", n), n, [&] { sig.Emit(1); });
            CHECK(calls == static_cast<std::int64_t>(n));

            RunLoad(log, std::format("Drop {} scoped handles", n), n, [&] { conns.clear(); });
            CHECK(sig.GetListenerCount() == 0);
            CHECK(LiveCounter::live == liveBefore);
        }
    }

    TEST_CASE("PerfSignal: load self-disconnect storm")
    {
        auto &log = GetPerfLog("Signal");
        log.LoadSection("Load: half the listeners disconnect themselves mid-emit");
        log.Note("The deferred erase queue removes each id with a full scan, so cost grows with n^2");

        for (size_t n : kStormCounts)
        {
            duin::Signal<int> sig;
            std::vector<duin::UUID> ids(n, duin::UUID::INVALID);
            std::int64_t calls = 0;
            for (size_t i = 0; i < n; ++i)
            {
                if (i % 2 == 0)
                    ids[i] = sig.Connect([&sig, &ids, &calls, i](int) {
                        ++calls;
                        sig.Disconnect(ids[i]);
                    });
                else
                    ids[i] = sig.Connect([&calls](int) { ++calls; });
            }

            RunLoad(log, std::format("Emit with {} self-disconnects, listeners={}", n / 2, n), n, [&] { sig.Emit(0); });
            CHECK(calls == static_cast<std::int64_t>(n));
            CHECK(sig.GetListenerCount() == n / 2);

            calls = 0;
            sig.Emit(0);
            CHECK(calls == static_cast<std::int64_t>(n / 2));
        }
    }

    TEST_CASE("PerfSignal: soak steady emit")
    {
        auto &log = GetPerfLog("Signal");
        log.SoakSection("Soak: steady emit");

        constexpr size_t listeners = 1000;
        constexpr size_t emitsPerStep = 100;

        duin::Signal<int> sig;
        std::int64_t calls = 0;
        for (size_t i = 0; i < listeners; ++i)
            sig.Connect([&calls](int) { ++calls; });

        std::int64_t emits = 0;
        RunSoak(log, std::format("Emit<int> listeners={} (ops = listener calls)", listeners), [&] {
            for (size_t e = 0; e < emitsPerStep; ++e)
                sig.Emit(static_cast<int>(e));
            emits += emitsPerStep;
            return emitsPerStep * listeners;
        });

        CHECK(calls == emits * static_cast<std::int64_t>(listeners));
        CHECK(sig.GetListenerCount() == listeners);
    }

    TEST_CASE("PerfSignal: soak frame churn")
    {
        auto &log = GetPerfLog("Signal");
        log.SoakSection("Soak: random connect / disconnect / emit churn");
        log.Note(
            std::format(
                "{} signals, up to {} listeners each, {} ops per step", kChurnSignals, kChurnCap, kChurnOpsPerStep));

        const std::int64_t liveBefore = LiveCounter::live;
        std::int64_t calls = 0;
        std::int64_t expectedCalls = 0;
        size_t mismatches = 0;

        {
            std::vector<ChurnSlot> slots(kChurnSignals);
            std::mt19937 rng(0xD0117u);
            std::uniform_int_distribution<int> opDist(0, 99);
            std::uniform_int_distribution<size_t> slotDist(0, kChurnSignals - 1);

            auto makeListener = [&calls]() { return [&calls, token = LiveToken{}](int) { ++calls; }; };

            RunSoak(log, "Churn (ops = signal operations)", [&] {
                for (size_t op = 0; op < kChurnOpsPerStep; ++op)
                {
                    ChurnSlot &slot = slots[slotDist(rng)];
                    const size_t count = slot.plain.size() + slot.scoped.size();
                    const int r = opDist(rng);

                    if (r < 30 && count < kChurnCap)
                    {
                        slot.plain.push_back(slot.sig.Connect(makeListener()));
                    }
                    else if (r < 50 && count < kChurnCap)
                    {
                        slot.scoped.push_back(slot.sig.ConnectScoped(makeListener()));
                    }
                    else if (r < 65 && !slot.plain.empty())
                    {
                        size_t idx = rng() % slot.plain.size();
                        slot.sig.Disconnect(slot.plain[idx]);
                        slot.plain[idx] = slot.plain.back();
                        slot.plain.pop_back();
                    }
                    else if (r < 80 && !slot.scoped.empty())
                    {
                        size_t idx = rng() % slot.scoped.size();
                        slot.scoped[idx] = std::move(slot.scoped.back());
                        slot.scoped.pop_back();
                    }
                    else if (r < 82)
                    {
                        slot.sig.DisconnectAll();
                        slot.plain.clear();
                        slot.scoped.clear();
                    }
                    else
                    {
                        expectedCalls += static_cast<std::int64_t>(count);
                        slot.sig.Emit(r);
                    }
                }

                for (auto &slot : slots)
                    mismatches += slot.sig.GetListenerCount() != slot.plain.size() + slot.scoped.size() ? 1 : 0;

                return kChurnOpsPerStep;
            });
        }

        CHECK(mismatches == 0);
        CHECK(calls == expectedCalls);
        CHECK(LiveCounter::live == liveBefore);
    }

}

} // namespace PerfSignal
